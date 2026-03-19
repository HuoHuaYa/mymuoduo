#include "Acceptor.h"
#include "InetAddress.h"
#include "Logger.h"


#include <errno.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

// #include <functional>
static int createNoneblocking() {
  int sockfd = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC,0);
  // 申请socketfd失败
  if (sockfd < 0) {
    LOG_FATAL("%s:%s:%d listen socket create error: %d \n", __FILE__,
              __FUNCTION__, __LINE__, errno);
  }
  // 奇怪
  return sockfd;
}
Acceptor::Acceptor(EventLoop *loop, const InetAddress &listenAddr,
                   bool reuseport)
    : loop_(loop), acceptSocket_(createNoneblocking()), // socket
      acceptChannel_(loop, acceptSocket_.fd()), listenning_(false) {
  acceptSocket_.setReuseAddr(true);
  acceptSocket_.setReusePort(true);
  acceptSocket_.bindAddress(listenAddr); // bind
  // TcpServer::start() -> Acceptor::listen  有新用户连接，要执行回调（connfd -> channel -> subloop）
  acceptChannel_.setReadCallback(std::bind(&Acceptor::handleRead, this));

}
Acceptor::~Acceptor() {
  acceptChannel_.disableAll();
  acceptChannel_.remove();
}
void Acceptor::listen() {
    listenning_ = true;
    acceptSocket_.listen();
    acceptChannel_.enableReading(); // acceptChannel_ => Poller
}

// listenfd 有事件发生，有新用户连接的回调函数
void Acceptor::handleRead(){
    InetAddress peerAddr;
    int connfd = acceptSocket_.accept(&peerAddr);
    if(connfd >= 0){
        if(newConnectionCallback_){
            // 发动轮询找一个subloop，唤醒，分发当前新客户端生成的channel
            newConnectionCallback_(connfd, peerAddr);
        }
        else {
            ::close(connfd);
        }
    }else {
        LOG_ERROR("%s:%s:%d accept err:%d \n", __FILE__, __FUNCTION__, __LINE__, errno);
        if(errno == EMFILE){
          LOG_ERROR("%s:%s:%d sockfd reached limit! \n", __FILE__, __FUNCTION__, __LINE__);
        }
    }
}