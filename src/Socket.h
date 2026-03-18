#pragma once
#include "noncopyable.h"

class InetAddress;
class Socket : noncopyable
{
public:
    explicit Socket(int sockfd) : sockfd_(sockfd) {}
    ~Socket();

    // 获取真实的底层文件描述符
    int fd() const { return sockfd_; }
    // 1. 绑定本机的 IP 和端口号
    void bindAddress(const InetAddress &localaddr);
    // 2. 开始监听
    void listen();
    // 3. 接受新客人的连接
    // 成功的话返回一个新客人专属的 fd，并把客人的 IP 和端口写进 peeraddr 里
    // 失败的话返回 -1
    int accept(InetAddress *peeraddr);

    // 半关闭：只关闭写端
    void shutdownwrite();
    // 禁用 Nagle 算法
    void setTcpNoDelay(bool on);
    // 允许重用本地地址
    void setReuseAddr(bool on);
    // 允许重用本地端口
    void setReusePort(bool on);
    // 开启 TCP 心跳保活机制
    void setKeepAlive(bool on);

private:
    const int sockfd_;
};