#pragma once 

#include "noncopyable.h"
#include "Timestamp.h"

#include <vector>
#include <unordered_map>
class Channel;
class EventLoop;
class Poller : noncopyable{
public:
  using ChannelList = std::vector<Channel*>;
  Poller(EventLoop *loop);
  virtual ~Poller() = default;
  // 所有io复用保留统一的接口
  virtual Timestamp poll(int timeoutMs,ChannelList *activeChannels) = 0;
  virtual void updateChannel(Channel *channel) = 0;
  virtual void removeChannel(Channel *channel) = 0;
  // 判断channel是否在当前的poller中
  bool hasChannel(Channel *channel) const;
  // eventloop通过该接口获取默认io复用具体实现
  static Poller * newDefaultPoller(EventLoop *loop);

protected:
  using ChannelMap = std::unordered_map<int , Channel *>;
  ChannelMap channels_;
private:  
EventLoop *ownerLoop_;
};