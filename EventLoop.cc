#include "EventLoop.h"
#include "Channel.h"
#include "Logger.h"
#include "Poller.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/eventfd.h>
#include <unistd.h>
// 防止一个线程创建多个eventloop,每个线程的这个变量都是独立的
__thread EventLoop *t_loopInThisThread = nullptr;
// 定义默认的Poller IO复用接口超时时间
const int kPollTimeMs = 10000;

// 创建wakeupfd，用来notify唤醒subReactor处理新来的channel
int createEventfd() {
  int evtfd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
  if (evtfd < 0) {
    LOG_FATAL("eventfd error: %d \n", errno);
  }
  return evtfd;
}

EventLoop::EventLoop()
    : looping_(false), quit_(false), callingPendingFunctors_(false),
      threadId_(CurrentThread::tid()), poller_(Poller::newDefaultPoller(this)),
      wakeupFd_(createEventfd()), wakeupChannel_(new Channel(this, wakeupFd_)) {
  LOG_DEBUG("EventLoop created %p in thread %d \n", this, threadId_);
  // 第一次初始化，他不应该绑定过线程
  if (t_loopInThisThread) {
    LOG_FATAL("Another Eventloop %p exists in this thread %d \n",
              t_loopInThisThread, threadId_);
  } else {
    t_loopInThisThread = this;
  }
  // 设置wakeupfd的事件类型，以及发生事件后的回调操作
  wakeupChannel_->setReadCallback(std::bind(&EventLoop::handleRead, this));
  // 每一个eventloop都将监听wakeupchannel的EPOLLIN事件
  wakeupChannel_->enableReading();
}

EventLoop::~EventLoop() {
  // 把事件置为kNoneEvent，表示对所有事件都不感兴趣
  wakeupChannel_->disableAll();
  // 把这个channel从poller中移除
  wakeupChannel_->remove();
  // fd对应的引用计数-1，告诉内核现在没有人用这个fd，可以给别人用了
  // fd数量有限，没有这个fd就会泄露
  ::close(wakeupFd_);
  t_loopInThisThread = nullptr;
}
void EventLoop::loop() {
  // 开始循环未退出
  looping_ = true;
  quit_ = false;
  LOG_INFO("EventLoop %p start looping \n", this);

  while (!quit_) {
    activeChannels_.clear();
    // 监听两类fd， 一种是client的fd，一种wakeupFd
    pollReturnTime_ = poller_->poll(kPollTimeMs, &activeChannels_);
    for (Channel *channel : activeChannels_) {
      // Poller监听那些channel发生了事件，然后上报给Eventloop，通知channel处理事件
      channel->handleEvent(pollReturnTime_);
    }
    // 执行当前Eventloop需要处理的回调操作
    // IO线程mainloop  ： accept   返回fd 《= channel ，分发给subloop
    // mainloop事先注册一个回调cb（需要subloop执行）
    // wakeup subloop，然后执行下面的方法，执行之前mainloop注册的cb操作（多个）
    doPendingFunctors();
  }

  LOG_INFO("EventLoop %p stop loopiing .\n", this);
}
// 退出事件循环
void EventLoop::quit() {
  quit_ = true;
  // 如果是在其他线程中调用quit（一个subloop（workerthread）中调用了mainloop的quit）
  // 唤醒这个线程再转一圈触发 quit_ ，退出
  if (!isInLoopThread()) {
    wakeup();
  }
}
// 在当前loop执行cb
void EventLoop::runInLoop(Functor cb) {

  if (isInLoopThread()) {
    cb();
  } else {
    // 不在当前loop线程
    // 唤醒loop所在线程执行cb
    queueInLoop(cb);
  }
}
// 把cb放入队列，唤醒loop所在线程，执行cb
void EventLoop::queueInLoop(Functor cb) {
  {
    std::unique_lock<std::mutex> lock(mutex_);
    pendingFunctors_.emplace_back(cb);
  }
  // 唤醒相应的，需要执行上面回调操作的线程
  // calling就是说我正在loop中，但是同时又有一批新的functor加进来了
  // 当前loop正在执行回调，但是又有新的回调
  if(!isInLoopThread() || callingPendingFunctors_){
    // 唤醒loop所在线程
    wakeup();

  }
}
void EventLoop::handleRead() {
  uint64_t one = 1;
  ssize_t n = read(wakeupFd_, &one, sizeof one);
  if (n != sizeof one) {
    LOG_ERROR("EventLoop::handleRead() reads %lu bytes instead of 8", n);
  }
}

// 唤醒loop所在的线程，向wakeupFd写
// wakeupChannel发生读事件，当前loop就会被唤醒
void EventLoop::wakeup(){   
 uint64_t one = 1;
 ssize_t n = write(wakeupFd_, &one, sizeof one);
 if(n != sizeof one){
    LOG_ERROR("EventLoop::wakeup() writes %lu bytes instead of 8 \nJ" , n);
 }
}
void EventLoop::updateChannel(Channel *channel){
    poller_->updateChannel(channel);
}
void EventLoop::removeChannel(Channel *channel){
    poller_->removeChannel(channel);
}
bool EventLoop::hasChannel(Channel *channel){
    return poller_->hasChannel(channel);
}
// 唤醒之后执行回调
void EventLoop::doPendingFunctors(){
    std::vector<Functor> functors;
    callingPendingFunctors_ = true;
    {
        std::unique_lock<std::mutex> lock(mutex_);
        functors.swap(pendingFunctors_);
    }
    for(const Functor &functor: functors){
        // 执行当前loop的回调操作
        functor();
    }
    callingPendingFunctors_ = false;
    // 如果自己刚好卡了这个timing，导致没有wakeup怎么办
    // 其实很傻，因为这证明当前线程不是在睡眠，
}