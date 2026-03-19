#pragma once

#include "Logger.h"
#include "Timestamp.h"
#include "noncopyable.h"
#include <functional>
#include <memory>
// 告诉编译器这个玩意是存在的，因此我们可以声明指针，引用，一旦涉及到了其中函数，或者实际分配内存就必须使用库
// 这个可以加快编译速度
class EventLoop;
// class Timestamp;
// Channel 理解为通道，封装了sockfd和感兴趣的event，比如epollin，epollout事件
// 绑定了poller返回的具体事件
class Channel : noncopyable {
public:
  // typedef std::function<void()> EventCallback;
  // 多态可调用体
  using EventCallback = std::function<void()>;
  using ReadEventCallback = std::function<void(Timestamp)>;

  Channel(EventLoop *loop, int fd);
  ~Channel();
  // fd得到poller通知后，处理事件的
  void handleEvent(Timestamp receiveTime);
  // 设置回调函数对象
  void setReadCallback(ReadEventCallback cb) { readCallback_ = std::move(cb); }
  void setWriteCallback(EventCallback cb) { writeCallback_ = std::move(cb); }
  void setCloseCallback(EventCallback cb) { closeCallback_ = std::move(cb); }
  void setErrorCallback(EventCallback cb) { errorCallback_ = std::move(cb); }
  // 防止channle被remove掉后，仍然执行回调操作
  void tie(const std::shared_ptr<void> &);

  int fd() const { return fd_; }
  int events() const { return events_; }
  void set_revents(int revt) { revents_ = revt; }

  // 设置fd相应的事件状态
  void enableReading() {
    events_ |= kReadEvent;
    update();
  }
  void disableReading() {
    events_ &= ~kReadEvent;
    update();
  }
  void enableWriting() {
    events_ |= kWriteEvent;
    update();
  }
  void disableWriting() {
    events_ &= ~kWriteEvent;
    update();
  }
  void disableAll() {
    events_ = kNoneEvent;
    update();
  }

  // 返回fd当前的事件状态
  bool isNoneEvent() const { return events_ == kNoneEvent; }
  bool isWriting() const { return events_ & kWriteEvent; }
  bool isReading() const { return events_ & kReadEvent; }

  int index() { return index_; }
  void set_index(int idx) { index_ = idx; }

  EventLoop *ownerLoop() { return loop_; }
  void remove();

private:
  void update();
  void handleEventWithGuard(Timestamp receiveTime);
  static const int kNoneEvent;
  static const int kReadEvent;
  static const int kWriteEvent;

  EventLoop *loop_; // 事件循环
  const int fd_;    // fd,poller监听对象
  int events_;      // 注册fd感兴趣的事件
  int revents_;     // poller返回的具体发生的事件
  int index_;

  std::weak_ptr<void> tie_;
  bool tied_;
  // Channel 知道获知fd最终发生的具体revents，所以他也要负责具体事件的回调操作
  ReadEventCallback readCallback_;
  EventCallback writeCallback_;
  EventCallback closeCallback_;
  EventCallback errorCallback_;
};