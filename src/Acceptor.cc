#include "Acceptor.h"
#include "Logger.h"
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include "EventLoop.h"
#include "InetAddress.h"
static int createNonblocking()
{
    // SOCK_STREAM 表示 TCP 连接
    // SOCK_NONBLOCK 极其关键！让大门变成非阻塞模式，防止 accept 卡死主线程
    // SOCK_CLOEXEC 防御性编程：如果当前进程 fork 出子进程，子进程会自动关闭这个 fd，防止泄漏
    int sockfd = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_TCP);
    if (sockfd < 0)
    {
        LOG_ERROR("listen socket create error:%d\n", errno);
    }
    return sockfd;
}

Acceptor::Acceptor(EventLoop *loop, const InetAddress &listenAddr, bool reuseport)
    : loop_(loop), accepSocket_(createNonblocking()), acceptChannel_(loop, accepSocket_.fd()), listening_(false)
{
    accepSocket_.setReuseAddr(true);
    accepSocket_.setReusePort(reuseport);

    accepSocket_.bindAddress(listenAddr);

    // 当有新客人连接（触发底层 fd 的可读事件）时，门铃会自动调用 Acceptor::handleRead 函数
    acceptChannel_.setReadCallback(std::bind(&Acceptor::handleRead, this));
}

Acceptor::~Acceptor()
{

    acceptChannel_.disableAll();
    acceptChannel_.remove();

    // 注意：不需要手动去关 acceptSocket_！
    // 因为 acceptSocket_ 是个栈上的局部对象，Acceptor 销毁时，它的析构函数会自动调用 close(fd)。
}

void Acceptor::listen()
{
    listening_ = true;
    accepSocket_.listen();
    acceptChannel_.enableReading();
}

void Acceptor::handleRead()
{
    InetAddress peerAddr(0);

    int connfd = accepSocket_.accept(&peerAddr);

    if (connfd > 0)
    {
        if (newConnectionCallback_)
        {
            newConnectionCallback_(connfd, peerAddr);
        }
        else
        {
            ::close(connfd);
        }
    }
    else
    {
        LOG_ERROR("accept error,errno: %d", errno);
    }
}
