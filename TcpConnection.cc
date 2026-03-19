#include "TcpConnection.h"
#include "Channel.h"
#include "EventLoop.h"
#include "Logger.h"
#include "Socket.h"

#include <errno.h>
#include <functional>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
static EventLoop *CheckLoopNotNull(EventLoop *loop) {
  if (loop == nullptr) {
    LOG_FATAL("%s:%s:%d TcpConnection loop is null! \n", __FILE__, __FUNCTION__,
              __LINE__);
  }
  return loop;
}

TcpConnection::TcpConnection(EventLoop *loop, const std::string &nameArg,
                             int sockfd, const InetAddress &localAddr,
                             const InetAddress &peerAddr)
    : loop_(CheckLoopNotNull(loop)), name_(nameArg), state_(kConnecting),
      reading_(true), socket_(new Socket(sockfd)),
      channel_(new Channel(loop, sockfd)), localAddr_(localAddr),
      peerAddr_(peerAddr), highWaterMark_(64 * 1024 * 1024) { // 64M
  // 给channel设定相应的回调函数，poller给channel通知感兴趣的事件发生，channel就会回调相应的操作函数
  channel_->setReadCallback(
      std::bind(&TcpConnection::handleRead, this, std::placeholders::_1));
  channel_->setWriteCallback(std::bind(&TcpConnection::handleWrite, this));
  channel_->setCloseCallback(std::bind(&TcpConnection::handleClose, this));
  channel_->setErrorCallback(std::bind(&TcpConnection::handleError, this));
  LOG_INFO("TcpConnectio::ctor[%s] at fd=%d\n", name_.c_str(), sockfd);
  // 保活机制
  socket_->setKeepAlive(true);
}

TcpConnection::~TcpConnection() {
  LOG_INFO("TcpConnection::dtor[%s] at fd=%d state=%d \n", name_.c_str(),
           channel_->fd(), (int)state_);
}

void TcpConnection::send(const std::string &buf) {
  if (state_ == kConnected) {
    if (loop_->isInLoopThread()) {
      sendInLoop(buf.c_str(), buf.size());
    } else {
      loop_->runInLoop(
          std::bind(&TcpConnection::sendInLoop, this, buf.c_str(), buf.size()));
    }
  }
}
// 能发就发，不能发放缓冲区存着
void TcpConnection::sendInLoop(const void *data, size_t len) {
  ssize_t nwrote = 0;
  size_t remaining = len;
  bool faultError = false;

  // 调用过shutdown，不能再发送了
  if (state_ == kDisconnected) {
    LOG_ERROR("disconnected, give up writing!");
    return;
  }

  // 该channel第一次进行写，并且缓冲区没有待发送数据
  if (!channel_->isWriting() && outputBuffer_.readableBytes() == 0) {
    // 内核缓存区传的慢，所以有可能muduo的缓存区的东西，要穿好几次给内核
    nwrote = ::write(channel_->fd(), data, len);
    if (nwrote >= 0) {
      remaining = len - nwrote;
      if (remaining == 0 && writeCompleteCallback_) {
        // 表示一次性就能够发送完成
        loop_->queueInLoop(
            std::bind(writeCompleteCallback_, shared_from_this()));
      }
    } else { // nwrote == 0
      // 如果不是内核的Tcp缓冲区满了
      nwrote = 0;
      if (errno != EWOULDBLOCK) {
        LOG_ERROR("TcpConnection::sendInLoop");
        // 连接重置发生错误
        if (errno == EPIPE || errno == ECONNRESET) // SIGPIPE  RESET
        {
          faultError = true;
        }
      }
    }
  }
  // 说明这次write没有全部发送，应该保存在缓冲区，给channel注册epoll out事件
  // poller发现Tcp的发送缓冲区有空间时，会通知相应的sockfd-channel，使用回调
  // 也就是调用TcpConnection::handlewrite ，把发送缓冲区全部发完为止
  if( !faultError && remaining > 0){
    // 目前发送缓冲区剩余的待发送数据长度
    size_t oldLen = outputBuffer_.readableBytes();
    // 如果oldlen >= highwaterMake_ 说明上次的高水位回调还没有完成
    if(oldLen + remaining >= highWaterMark_ && oldLen < highWaterMark_ && highWaterMarkCallback_){
        loop_->queueInLoop(std::bind(highWaterMarkCallback_,shared_from_this(),oldLen+remaining));
    }
    outputBuffer_.append((char*)data + nwrote,remaining);
    if(!channel_->isWriting()){
        // 不注册poller就不会为channel通知对应的epollout
        channel_->enableWriting();
    }
  }
}

void TcpConnection::handleRead(Timestamp receiveTime) {
  int savedErrno = 0;
  ssize_t n = inputBuffer_.readFd(channel_->fd(), &savedErrno);
  if (n > 0) {
    // 已建立连接的用户，有可读时间发生，调用用户传入的回调操作
    messageCallback_(shared_from_this(), &inputBuffer_, receiveTime);
  } else if (n == 0) {
    handleClose();
  } else {
    errno = savedErrno;
    LOG_ERROR("TcpConnection::handleRead\n");
    handleError();
  }
}

void TcpConnection::handleWrite() {
  if (channel_->isWriting()) {
    int savedErrno = 0;
    ssize_t n = outputBuffer_.writeFd(channel_->fd(), &savedErrno);
    if (n > 0) {
      outputBuffer_.retrieve(n);
      // 如果可读空间满了，就不让继续写了
      if (outputBuffer_.readableBytes() == 0) {
        channel_->disableWriting();
        if (writeCompleteCallback_) {
          loop_->queueInLoop(
              std::bind(writeCompleteCallback_, shared_from_this()));
        }
        if (state_ == kDisconnecting) {
          shutdownInLoop();
        }
      }
    } else {
      LOG_ERROR("TcpConnection::handleWrite\n");
    }
  } else {
    LOG_ERROR("TcpConnection fd=%d is down,no more writing\n", channel_->fd());
  }
}
void TcpConnection::handleClose() {
  LOG_INFO("fd=%d state=%d \n", channel_->fd(), (int)state_);
  setState(kDisconnected);
  channel_->disableAll();

  TcpConnectionPtr connPtr(shared_from_this());
  // 执行连接关闭的回调
  connectionCallback_(connPtr);
  // 执行关闭回调
  closeCallback_(connPtr);
}
void TcpConnection::handleError() {
  int optval;
  socklen_t optlen = sizeof optval;
  int err = 0;
  // 去内核中收集对应fd的error信息，放入optval中
  if (::getsockopt(channel_->fd(), SOL_SOCKET, SO_ERROR, &optval, &optlen) <
      0) {
    err = errno;
  } else {
    err = optval;
  }
  LOG_ERROR("handleERROR name:%s - SO_ERROR:%d \n", name_.c_str(), err);
}


void TcpConnection::connectEstablished(){
    setState(kConnected);
    channel_->tie(shared_from_this());
    // 向poller注册channel的epollin事件
    channel_->enableReading();


    // 新连接简历，执行回调
    connectionCallback_(shared_from_this());
}

void TcpConnection::connectDestroyed(){
  if(state_ == kConnected){
    setState(kDisconnected);
    // 把channel所有感兴趣的事件，从poller中del掉
    channel_->disableAll();
    connectionCallback_(shared_from_this());
  }
  // 把channel从poll删掉
  channel_->remove();
}


void TcpConnection::shutdown(){
    if(state_ == kConnected){
        setState(kDisconnecting);
        loop_->runInLoop(std::bind(&TcpConnection::shutdownInLoop,this));
    }
}
void TcpConnection::shutdownInLoop(){
    // 说明out缓冲区发送完成了
    if(!channel_->isWriting()){

        socket_->shutdownWrite();
    }
}