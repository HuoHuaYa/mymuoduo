#pragma once
#include "noncopyable.h"
#include "Channel.h"
#include "Socket.h"
// #include <sys/socket.h>
#include <functional>
class EventLoop;
class InetAddress;

class Acceptor : noncopyable {
public:
    using NewConnectionCallback = std::function<void(int sockfd, const InetAddress&)>;

    Acceptor(EventLoop *loop, const InetAddress &listenAddr, bool reuseport);
    ~Acceptor();
    void setNewConnectionCallback(const NewConnectionCallback &cb){
        newConnectionCallback_ = cb;
    }
    bool listinning() const {return listenning_;}
    void listen();
private:
  void handleRead();
// baseloop
  EventLoop *loop_;
  Socket acceptSocket_;
  Channel acceptChannel_;
  NewConnectionCallback newConnectionCallback_;
  bool listenning_;
};