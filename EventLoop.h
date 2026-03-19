#pragma once
#include "noncopyable.h"
#include "Timestamp.h"
#include "CurrentThread.h"
#include <functional>
#include <vector>
#include <atomic>
#include <memory>
#include <mutex>
class Channel;
class Poller;
// 事件循环类，主要包含两个大模块一个是 Channel ，poller（epoll的抽象）
class EventLoop {
public:
  using Functor = std::function<void()>;


  EventLoop();
  ~EventLoop();
  // 开启事件循环
  void loop();
  // 退出
  void quit();
  
  Timestamp pollReturnTime() const {return pollReturnTime_;}
  // 在当前loop执行
  void runInLoop(Functor cb);
  // 把cb放入队列，唤醒loop所在线程，执行cb
  void queueInLoop(Functor cb);
  // 唤醒loop所在线程
  void wakeup();
  // EventLoop的方法-》Poller的方法
  void updateChannel(Channel *channel);
  void removeChannel(Channel *channel);

  bool hasChannel(Channel *channel);

  // 判断Eventloop对象是否在自己的线程里
  bool isInLoopThread()const {return threadId_ == CurrentThread::tid();}
private:
    void handleRead();
    void doPendingFunctors();

    using ChannelList = std::vector<Channel*>;
    std::atomic_bool looping_; // 原子操作cas锁
    std::atomic_bool quit_;     // 标志退出loop循环
    const pid_t threadId_; // 当前loop所在线程的id
    Timestamp pollReturnTime_; //poller返回发生事件的channels的时间点
    std::unique_ptr<Poller> poller_;
    
    int wakeupFd_; // 当mainloop获取一个新用户的channel，通过轮训算法选择一个subloop，通过该成员唤醒subloop
    std::unique_ptr<Channel> wakeupChannel_;
    
    ChannelList activeChannels_;
    // Channel *currentActiveChannel_;
    
    
    std::atomic_bool callingPendingFunctors_; //标志当前loop是否需要执行回调操作
    std::vector<Functor> pendingFunctors_; // 存储loop需要执行的所有回调操作
    std::mutex mutex_; // 互斥锁，保护上面vector容器的线程安全操作

};