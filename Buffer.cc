#include "Buffer.h"

#include <sys/uio.h>
#include <errno.h>
#include <unistd.h>
// 从fd上读取数据,Poller工作在LT模式
// buffer缓存区有大小，但是fd上读数据不知道tcp（流式）数据大小
// 完美解决缓存区内存分配大小都不好的问题
ssize_t Buffer::readFd(int fd,int* saveErrno){
    // 栈上内存空间 64k，用来装缓冲区装不下去的部分
    char extrabuf[65536] = {0};
    // 用来分散系统调用
    struct iovec vec[2];
    const size_t writable = writableBytes();
    vec[0].iov_base = begin() + writerIndex_;
    vec[0].iov_len = writable;

    vec[1].iov_base = extrabuf;
    vec[1].iov_len = sizeof extrabuf;

    const int iovcnt = (writable < sizeof extrabuf) ? 2 : 1;
    // 选择用几个人读，vec[0] 不够用，就用vec[1]读
    const ssize_t n = ::readv(fd, vec,iovcnt);
    if(n < 0){
        *saveErrno = errno;
    } else if( n <= writable) { // Buffer缓冲区够存储读出来的数据
        writerIndex_ += n;
    } else {
        writerIndex_ = buffer_.size();
        // 开始写n - writable大小的数据
        append(extrabuf, n - writable); 
    }
    return n;
}
ssize_t Buffer::writeFd(int fd,int* saveErrno) {
    ssize_t n = ::write(fd, peek(),readableBytes());
    if(n < 0) {
        *saveErrno = errno;
    }
    return n;
}