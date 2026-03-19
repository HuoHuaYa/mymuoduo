#pragma once

#include <string>
#include <vector>
// 0 <= readerIndex <= writerIndex <= size

// 网络库底层的缓冲器类型定义
class Buffer {
public:
  // 表示发了多长的数据
  static const size_t kCheapPrepend = 8;
  //
  static const size_t kInitialSize = 1024;

  explicit Buffer(size_t initialSize = kInitialSize)
      : buffer_(kCheapPrepend + kInitialSize), readerIndex_(kCheapPrepend),
        writerIndex_(kCheapPrepend) {}
  // 可读大小
  size_t readableBytes() const { return writerIndex_ - readerIndex_; }
  //
  size_t writableBytes() const { return buffer_.size() - writerIndex_; }

  size_t prependableBytes() const { return readerIndex_; }

  // 返回缓冲区中可读数据的起始地址
  const char *peek() const { return begin() + readerIndex_; }
  // onMessage string <- buffer_
  void retrieve(size_t len) {
    if (len < readableBytes()) {
      // 只读了可读缓存区len长度
      readerIndex_ += len;
    } else { // len == readableBytes()
      retrieveAll();
    }
  }

  void retrieveAll() { readerIndex_ = writerIndex_ = kCheapPrepend; }
  // onMessage 函数上报的Buffer数据，转成string类型的数据返回
  std::string retrieveAllAsString() {

    return retrieveAsString(readableBytes());
  }
  std::string retrieveAsString(size_t len) {
    std::string result(peek(), len);
    // 上面把可读数据读取出，这里对缓冲区进行复位操作
    retrieve(len);
    return result;
  }

  void ensureWritableBytes(size_t len) {
    if (writableBytes() < len) {
      // 需要扩容

      makeSpace(len);
    } else {
      // 直接写
    }
  }

  char *beginWrite() { return begin() + writerIndex_; }
  const char *beginWrite() const { return begin() + writerIndex_; }
  // 先确保有len的空间拿去写，然后写
  void append(const char *data, size_t len) {
    ensureWritableBytes(len);
    std::copy(data, data + len, beginWrite());
    writerIndex_ += len;
  }
  // 从fd上读取数据
  ssize_t readFd(int fd, int *saveErrno);
  ssize_t writeFd(int fd, int *saveErrno);

private:
  char *begin() {
    // it.operator*() -> &
    return &*buffer_.begin();
  }
  const char *begin() const { return &*buffer_.begin(); }
  void makeSpace(size_t len) {
    // 随着可读推进，prependable会变大，这些位置就空闲出来了，如果把这些空闲位置都算上还不行
    // 那就只能让buffer扩容
    if (writableBytes() + prependableBytes() < len + kCheapPrepend) {
      buffer_.resize(writerIndex_ + len);
    } else {
      // 读之后空出来的位置，可以填补
      size_t readable = readableBytes();
      // 从readerindex 到 writeindex 全部移到以kCheapPrepend开头的地方
      std::copy(begin() + readerIndex_, begin() + writerIndex_,
                begin() + kCheapPrepend);
      readerIndex_ = kCheapPrepend;
      writerIndex_ = readerIndex_ + readable;
    }
  }
  std::vector<char> buffer_;
  size_t readerIndex_;
  size_t writerIndex_;
};