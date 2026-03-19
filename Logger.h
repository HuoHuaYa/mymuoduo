#pragma once

#include <iostream>
#include <string>

#include "noncopyable.h"

// 定义日志级别 info （正常）  error   fatal   debug
enum LogLevel {
  INFO,  // 普通信息
  ERROR, // 错误信息
  FATAL, // core信息
  DEBUG, // 调试信息
};

#define LOG_INFO(logmsgFormat, ...)                                            \
  do {                                                                         \
    Logger &logger = Logger::instance();                                       \
    logger.setLoggerLevel(INFO);                                               \
    char buf[1024] = {0};                                                      \
    snprintf(buf, 1024, logmsgFormat, ##__VA_ARGS__);                          \
    logger.log(buf);                                                           \
  } while (0)
#define LOG_ERROR(logmsgFormat, ...)                                           \
  do {                                                                         \
    Logger &logger = Logger::instance();                                       \
    logger.setLoggerLevel(ERROR);                                              \
    char buf[1024] = {0};                                                      \
    snprintf(buf, 1024, logmsgFormat, ##__VA_ARGS__);                          \
    logger.log(buf);                                                           \
  } while (0)
#define LOG_FATAL(logmsgFormat, ...)                                           \
  do {                                                                         \
    Logger &logger = Logger::instance();                                       \
    logger.setLoggerLevel(FATAL);                                              \
    char buf[1024] = {0};                                                      \
    snprintf(buf, 1024, logmsgFormat, ##__VA_ARGS__);                          \
    logger.log(buf);                                                           \
    exit(-1);                                                                  \
  } while (0)
#ifdef MUDEBUG
#define LOG_DEBUG(logmsgFormat, ...)                                           \
  do {                                                                         \
    Logger &logger = Logger::instance();                                       \
    logger.setLoggerLevel(DEBUG);                                              \
    char buf[1024] = {0};                                                      \
    snprintf(buf, 1024, logmsgFormat, ##__VA_ARGS__);                          \
    logger.log(buf);                                                           \
  } while (0)
#else
#define LOG_DEBUG(LogmsgFormat, ...)
#endif

// 输出日志类
class Logger : noncopyable {
public:
  static Logger &instance();
  void setLoggerLevel(int level);
  // 写日志
  void log(std::string msg);

private:
  int logLevel_;
  Logger() : logLevel_(INFO) {}
};