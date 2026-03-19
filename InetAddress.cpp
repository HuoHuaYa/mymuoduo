#include "InetAddress.h"

#include <strings.h>
#include <string.h>
// #include <string>

InetAddress::InetAddress(uint16_t port, std::string ip) {
  // 将addr的所有数据，全部变0
  bzero(&addr_, sizeof addr_);
  addr_.sin_family = AF_INET;
  addr_.sin_port = htons(port);
  // inet_addr把ip（192.168.1.1)翻译成一个32位无符号整数
  // 转换成c语言的字符数组指针
  addr_.sin_addr.s_addr = inet_addr(ip.c_str());
}

std::string InetAddress::toIp() const{
    char buf[64] =  {0};
    ::inet_ntop(AF_INET, &addr_.sin_addr, buf, sizeof buf);
    return buf;
}
uint16_t InetAddress::toPort() const{
    return ntohs(addr_.sin_port);
}
std::string InetAddress::toIpPort() const{
    char buf[64] = {0};
    ::inet_ntop(AF_INET, &addr_.sin_addr, buf, sizeof buf);
    size_t end = strlen(buf);
    uint16_t port = ntohs(addr_.sin_port);
    sprintf(buf + end , ":%u", port);
    return buf;
}
#include <iostream>
int main(){
    InetAddress addr(8080);
    std::cout<< addr.toIpPort() <<std::endl;
    return 0;
}