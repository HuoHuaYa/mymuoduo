#include "Thread.h"
#include "CurrentThread.h"

#include <semaphore.h>
#include <cstdio>
std::atomic_int Thread::numCreated_(0);

Thread::Thread(ThreadFunc fuc, const std::string &name): started_(false), 
joined_(false), tid_(0), func_(std::move(fuc)),
name_(name) {
  setDefaultName();    
}
Thread::~Thread(){
  if(started_ && !joined_){
    thread_->detach();
  }
}
void Thread::start(){
    started_ = true;
    sem_t sem;
    sem_init(&sem, false, 0);
    thread_ = std::shared_ptr<std::thread> (new std::thread([&](){
    // 获取线程的tid
      tid_ = CurrentThread::tid();
      sem_post(&sem);
      func_();

    }));
    // 必须等待上面新线程获取tid,但是线程执行是无序的，这里要特殊处理
    sem_wait(&sem);
}
void Thread::join(){
    joined_ = true;
    thread_->join();
}
void Thread::setDefaultName(){
    int num = ++numCreated_;
    if(name_.empty()){
        char buf[32] = {0};
        snprintf(buf,sizeof buf, "Thread %d",num);
        name_= buf;
    }
}