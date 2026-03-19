#include "Channel.h"
#include "EventLoop.h"
#include <sys/epoll.h>
const int Channel::kNoneEvent = 0;
// 常规读和紧急读
const int Channel::kReadEvent = EPOLLIN | EPOLLPRI;
// 写
const int Channel::kWriteEvent = EPOLLOUT;

Channel::Channel(EventLoop *loop, int fd)
    : loop_(loop), fd_(fd), events_(0), revents_(0), index_(-1), tied_(false) {}

Channel::~Channel() {}



// 一个TcpConnection新连接创建时
void Channel::tie(const std::shared_ptr<void> &obj) {
  tie_ = obj;
  tied_ = true;
}
// 改变channel所表示fd 的 事件后，update负责在poller里面更改fd相应的epoll_ctl
//
void Channel::update() {
  // 通过channel 所属的eventloop，调用poller方法，注册fd events事件
  // add code...
  loop_->updateChannel(this);
}
// 在channel所属的eventloop中当前的channel删掉
void Channel::remove() {
  // add code...
  loop_->removeChannel(this);
}

void Channel::handleEvent(Timestamp receiveTime) {
  if (tied_) {
    std::shared_ptr<void> guard = tie_.lock();
    // 保证执行的时候TcpConnection一定还活着
    if (guard) {
      handleEventWithGuard(receiveTime);
    }
  } else {
    handleEventWithGuard(receiveTime);
  }
}
// 根据poller通知channel发生的具体事件，有channel负责调用具体的回调操作
void Channel::handleEventWithGuard(Timestamp receiveTime) {

  LOG_INFO("channel handleEvent revents:%d\n", revents_);
  // 连接断开，并且没有可以读的东西，就启动close回调
  if ((revents_ & EPOLLHUP) && !(revents_ & EPOLLIN)) {
    if (closeCallback_) {
      closeCallback_();
    }
  }
  if (revents_ & EPOLLERR) {
    if (errorCallback_) {
      errorCallback_();
    }
  }
  if (revents_ & (EPOLLIN | EPOLLPRI)) {
    if (readCallback_) {
      readCallback_(receiveTime);
    }
  }
  if (revents_ & EPOLLOUT) {
    if (writeCallback_) {
      writeCallback_();
    }
  }
}