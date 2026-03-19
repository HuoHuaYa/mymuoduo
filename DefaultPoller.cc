#include "Poller.h"
#include "EPollPoller.h"
#include <stdlib.h>
Poller* Poller::newDefaultPoller(EventLoop *loop){
    if(::getenv("MUDUO_USE_POLLL")){
        return nullptr;// poller
    }
    else{
        return new EPollPoller(loop);// epoller
    }
}