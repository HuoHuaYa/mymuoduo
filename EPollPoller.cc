#include "EPollPoller.h"
#include "Logger.h"
#include "Channel.h"
#include <errno.h>
#include <unistd.h>
#include <string.h>
const int kNew = -1; // channel成员index初始化-1，表示channel未添加到poller中
const int kAdded = 1;   // 一个channel已经添加入poller
const int kDeleted = 2; // channel从poller中删除

EPollPoller::EPollPoller(EventLoop *loop)
    : Poller(loop), epollfd_(::epoll_create1(EPOLL_CLOEXEC)),
      events_(kInitEventListSize) {
  if (epollfd_ < 0) {
    LOG_FATAL("epoll_create error:%d \n", errno);
  }
}
EPollPoller::~EPollPoller() { ::close(epollfd_); }

Timestamp EPollPoller::poll(int timeoutMs, ChannelList *activeChannels) {
    // 合理
    LOG_INFO("func = %s => fd total count: %lu \n",__FUNCTION__,channels_.size());
    // events_是vector，这样获取第一个元素的指针
    int numEvents = ::epoll_wait(epollfd_,&*events_.begin(),static_cast<int>(events_.size()) , timeoutMs);
    int saveErrno = errno;
    Timestamp now(Timestamp::now());
    if(numEvents > 0){
        LOG_INFO("%d events happened \n" , numEvents);
        fillActiveChannels(numEvents, activeChannels);
        if(numEvents == events_.size()){
            events_.resize(events_.size() * 2);
        }
    }else if(numEvents == 0){
        LOG_DEBUG("%s timeout \n",__FUNCTION__);
    } else{
        if(saveErrno != EINTR){
            errno = saveErrno;
            LOG_ERROR("EPollPoller::poll() error!");
        }
    }
    return now;
}
// channel update，remove -》 eventloop updatechannel，reomvechannel-》poller
// eventloop(poller.poll) : channel   Poller(channelmap <fd,channel*>)
void EPollPoller::updateChannel(Channel *channel) {
    const int index = channel->index();
    LOG_INFO("func = %s => fd = %d  events = %d index = %d \n" , __FUNCTION__,channel->fd(),channel->events(),index);
    // 这个channel不在poller中不是新的，就是被删过
    if(index == kNew || index == kDeleted){
        if(index == kNew){
            int fd = channel->fd();
            channels_[fd] = channel;
        }
        channel->set_index(kAdded);
        update(EPOLL_CTL_ADD, channel);
    } else {
        int fd = channel->fd();
        // 这个channel在poller中
        // 不是被删了，就是改变
        if(channel->isNoneEvent()){
            update(EPOLL_CTL_DEL, channel);
            channel->set_index(kDeleted);
        }else{
            update(EPOLL_CTL_MOD,channel);
        }
    }
}
// 从poller中删除channel
void EPollPoller::removeChannel(Channel *channel) {
    int fd = channel->fd();
    channels_.erase(fd);
    LOG_INFO("func = %s => fd = %d \n" , __FUNCTION__, fd);
    int index = channel->index();
    // 如果他在channel的状态是added就说明还在poller中，要主动删除
    if(index == kAdded){
        update(EPOLL_CTL_DEL,channel);
    }

    channel->set_index(kNew);
}
void EPollPoller::fillActiveChannels(int numEvents,
                                     ChannelList *activeChannels) const {
    for(int i = 0;i<numEvents;i++){
        Channel *channel = static_cast<Channel*>(events_[i].data.ptr);
        channel->set_revents(events_[i].events);
        activeChannels->push_back(channel);
    }
}
// 更新channel通道
void EPollPoller::update(int operation, Channel *channel) {
    epoll_event event;
    memset(&event,0,sizeof event);
    int fd = channel->fd();
    event.events = channel->events();
    // event.data.fd = fd;
    // data是一个联合体，共用内存，上面这行和下面这行会导致指向地址改变，出现错误
    event.data.ptr = channel;
    if(::epoll_ctl(epollfd_, operation,fd,&event) < 0){
        if(operation == EPOLL_CTL_DEL){
            LOG_ERROR("epoll_ctl del error: %d \n",errno);
        }else{
            LOG_FATAL("epoll_ctl add/mod error:%d \n",errno);
        }
    }
}