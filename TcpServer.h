#pragma once

#include "Acceptor.h"
#include "Callbacks.h"
#include "EventLoop.h"
#include "EventLoopThreadPool.h"
#include "TcpConnection.h"
#include "InetAddress.h"
#include "noncopyable.h"
#include "Buffer.h"


#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
// 对外服务器编程使用的类
class TcpServer : noncopyable {
public:
  using ThreadInitCallback = std::function<void(EventLoop *)>;

  enum Option {
    kNoReusePort,
    kReusePort,
  };

  TcpServer(EventLoop *loop, const InetAddress &listenAddr,
            const std::string &nameArg, Option option = kNoReusePort);
  ~TcpServer();

  void setThreadInitcallback(const ThreadInitCallback &cb) {
    threadInitCallback_ = cb;
  }
  void setConnectionCallback(const ConnectionCallback &cb) {
    connectionCallback_ = cb;
  }
  void setMessageCallback(const MessageCallback &cb) { messageCallback_ = cb; }
  void setWriteCompleteCallback(const WriteCompleteCallback &cb) {
    writeCompleteCallback_ = cb;
  }
  // 设置底层subloop个数
  void setThreadNum(int numThreads);

  // 开启服务器监听
  void start();

private:
  // 根据轮询算法选择一个subloop，唤醒它，把connfd封装程Channel分发给subloop
  void newConnection(int sockfd, const InetAddress &peerAddr);
  void removeConnection(const TcpConnectionPtr &conn);
  void removeConnectionInLoop(const TcpConnectionPtr &conn);

  using ConnectionMap = std::unordered_map<std::string, TcpConnectionPtr>;
  // baseloop   用户定义的loop
  EventLoop *loop_;

  const std::string ipPort_;
  const std::string name_;

  // 运行在mainloop，监听新连接事件
  std::unique_ptr<Acceptor> acceptor_;

  std::shared_ptr<EventLoopThreadPool> threadPool_;

  // 有新连接时的回调
  ConnectionCallback connectionCallback_;
  // 有读写消息的回调
  MessageCallback messageCallback_;
  // 消息发送完成以后的回调
  WriteCompleteCallback writeCompleteCallback_;

  // loop线程初始化的回调
  ThreadInitCallback threadInitCallback_;

  std::atomic_int started_;

  int nextConnId_;
  // 保存所有的tcp连接
  ConnectionMap connections_;


};