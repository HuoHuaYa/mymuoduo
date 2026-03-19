#pragma once
#include <string>
#include <netinet/in.h>
#include <arpa/inet.h>
class InetAddress{
public:
    explicit InetAddress(uint16_t port = 0, std::string ip = "127.0.0.1");
    explicit InetAddress(const sockaddr_in &addr) : addr_(addr){}
    std::string toIp() const;
    std::string toIpPort() const;
    uint16_t toPort() const;
    // sockaddr的进化，但是不能完全代替，因为bind需要强转成sockaddr
    const sockaddr_in* getSockAddr() const {return &addr_;}


    void setSockAddr(const sockaddr_in &addr){
        addr_= addr;
    }
private:
    sockaddr_in addr_;
};