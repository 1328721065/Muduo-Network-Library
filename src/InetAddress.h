#pragma once
#include <arpa/inet.h>
#include <netinet/in.h>
#include <string>
class InetAddress
{
public:
    // 1.给人类用的构造函数：传入指定的 IP 和 端口号 默认 IP 为本地回环地址 127.0.0.1s
    explicit InetAddress(uint16_t port, std::string ip = "127.0.0.1");
    // 2. 给机器用的构造函数：直接用底层的 sockaddr_in 结构体来初始化
    explicit InetAddress(const sockaddr_in &addr);
    std::string toIp() const;                  // 3. 将底层的网络字节序，反向翻译为人类可读的字符串 IP
    std::string toIpPort() const;              // 4. 将底层的网络字节序，反向翻译为字符串 "IP:Port"
    uint16_t toPort() const;                   //// 5. 获取人类可读的端口号 (主机字节序)
    const sockaddr_in *getSockAddr() const;    // 6.获取内部的 sockaddr_in 结构体指针
    void setSockAddr(const sockaddr_in &addr); // 7. 设置内部的 sockaddr_in 结构体

private:
    sockaddr_in addr_;
};