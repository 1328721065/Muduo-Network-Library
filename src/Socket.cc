#include "Socket.h"
#include <unistd.h>
#include "InetAddress.h"
#include "Logger.h"
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/tcp.h>
#include <string.h>
Socket::~Socket()
{
    // 只要这个 C++ 对象死亡，底层的网络插口瞬间被拔掉！
    ::close(sockfd_);
}

void Socket::bindAddress(const InetAddress &localaddr)
{
    if (0 != bind(sockfd_, (sockaddr *)localaddr.getSockAddr(), sizeof(sockaddr_in)))
    {
        LOG_FATAL("bind sockfd:%d fail \n", sockfd_);
    }
}

void Socket::listen()
{
    // 1024 是内核维护的全连接队列（已经完成三次握手但还没被 accept 拿走）的最大长度
    if (0 != ::listen(sockfd_, 1024))
    {
        LOG_FATAL("listen sockfd:%d fail \n", sockfd_);
    }
}

int Socket::accept(InetAddress *peeraddr)
{
    sockaddr_in addr;
    socklen_t len = sizeof(addr);
    bzero(&addr, len);
    // accept4 可以在接收连接的瞬间，直接把产生的新 fd 设置为非阻塞（SOCK_NONBLOCK）！
    // 这比“先 accept 拿到 fd，再去调 fcntl 设置非阻塞”少了一次系统调用
    int connfd = ::accept4(sockfd_, (sockaddr *)&addr, &len, SOCK_NONBLOCK | SOCK_CLOEXEC);

    if (connfd > 0)
    {
        // 把内核写满信息的 addr，塞给 C++ 包装对象 peeraddr
        peeraddr->setSockAddr(addr);
    }
    return connfd;
}

void Socket::shutdownwrite()
{
    // shutdown只是切断连接通道，但套接字本身依然存在
    if (::shutdown(sockfd_, SHUT_WR) < 0)
    {
        LOG_ERROR("shutdownWrite error");
    }
}
// int setsockopt(int sockfd, int level, int optname, const void *optval, socklen_t optlen);
//  level (协议层)：指定要操作的协议层级。最常见的是 SOL_SOCKET（套接字层），此外还有 IPPROTO_TCP（TCP 层）、IPPROTO_IP（IP 层）等。
//  optname (选项名)：这是你要修改的具体选项，必须和 level 配合使用。
//  optval 和 optlen：指向一个缓冲区，里面存放着选项的新值及其长度。

void Socket::setTcpNoDelay(bool on)
{
    int optval = on ? 1 : 0;
    ::setsockopt(sockfd_, IPPROTO_TCP, TCP_NODELAY, &optval, static_cast<socklen_t>(sizeof(optval)));
}

void Socket::setReuseAddr(bool on)
{
    int optval = on ? 1 : 0;
    // 允许重用本地地址
    ::setsockopt(sockfd_, SOL_SOCKET, SO_REUSEADDR, &optval, static_cast<socklen_t>(sizeof(optval)));
}
void Socket::setReusePort(bool on)
{
    int optval = on ? 1 : 0;
    // 允许重用本地端口
    ::setsockopt(sockfd_, SOL_SOCKET, SO_REUSEPORT, &optval, static_cast<socklen_t>(sizeof(optval)));
}

void Socket::setKeepAlive(bool on)
{
    int optval = on ? 1 : 0;
    // 开启内核级别的 TCP 探活机制
    ::setsockopt(sockfd_, SOL_SOCKET, SO_KEEPALIVE, &optval, static_cast<socklen_t>(sizeof(optval)));
}