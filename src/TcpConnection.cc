#include "TcpConnection.h"
#include "Logger.h"
#include "Socket.h"
#include "Channel.h"
#include "EventLoop.h"
#include <functional>
#include <errno.h>
TcpConnection::TcpConnection(EventLoop *loop, const std::string &name, int sockfd, const InetAddress &localAddr, const InetAddress &peerAddr)
    : loop_(loop), name_(name), state_(kConnecting), reading_(true), socket_(new Socket(sockfd)), channel_(new Channel(loop, sockfd)), localAddr_(localAddr), peerAddr_(peerAddr), highWaterMark_(64 * 1024 * 1024)
{
    // 只要底层 fd 发生对应的事件，Channel 就会自动调用绑定的这些 handleXXX 函数
    channel_->setReadCallback([this](Timestamp receiveTime)
                              { handleRead(receiveTime); });
    // 写事件：不需要额外参数
    channel_->setWriteCallback([this]()
                               { handleWrite(); });
    // 关闭事件：不需要额外参数
    channel_->setCloseCallback([this]()
                               { handleClose(); });
    // 错误事件：不需要额外参数
    channel_->setErrorCallback([this]()
                               { handleError(); });

    LOG_INFO("TcpConnection::ctor[%s] at fd=%d\n", name_.c_str(), sockfd);
    socket_->setKeepAlive(true);
}

TcpConnection::~TcpConnection()
{
    LOG_INFO("TcpConnection::dtor[%s] at fd=%d state=%d", name_.c_str(), channel_->fd(), (int)state_);
}

void TcpConnection::send(const std::string &message)
{
    if (state_ == kConnected)
    {
        // 如果业务程序员是在其他的业务线程里调用的 send，绝对不能直接去操作底层的 socket 和 buffer！
        // 必须把它打包成小纸条，扔回给这张桌子专属的那个服务员（ioLoop）去执行！
        if (loop_->isInLoopThread())
        {
            sendInloop(message);
        }
        else
        {
            loop_->runInLoop([this, message]()
                             { sendInloop(message); });
        }
    }
}

void TcpConnection::sendInloop(const std::string &message)
{
    ssize_t nwrote = 0;                // 已发送数据量
    size_t remaining = message.size(); // 未发送数据量
    bool faultError = false;

    if (state_ == kDisconnected)
    {
        LOG_ERROR("disconnected, give up writing!");
        return;
    }

    // 表示channel_第一次写数据，而且缓冲区没有待发送数据
    // isWriting会读取内部标识符，enableWriting/disableWriting改变此标识符
    if (!channel_->isWriting() && outputBuffer_.readableBytes() == 0)
    {
        nwrote = ::write(channel_->fd(), message.data(), message.size());
        if (nwrote >= 0)
        {
            remaining = message.size() - nwrote;
            if (remaining == 0 && writeCompleteCallback_)
            {
                std::shared_ptr<TcpConnection> guard(shared_from_this());
                loop_->queueInLoop([this, guard]()
                                   { if(writeCompleteCallback_){
                                    writeCompleteCallback_(guard);
                                   } });
            }
            else
            {
                nwrote = 0;
                //// 如果内核缓冲区满了 (EWOULDBLOCK)，不算是真正的错误，等下存到 Buffer 里就行
                if (errno != EWOULDBLOCK)
                {
                    LOG_ERROR("TcpConnection::sendInLoop");
                    faultError = true;
                }
            }
        }
    }

    // 刚才没发完（或者根本没发），剩下的数据全部扣进发送盘（outputBuffer_）里！
    if (!faultError && remaining > 0)
    {
        outputBuffer_.append(message.data() + nwrote, remaining);
        // 给呼叫器注册“可写事件（EPOLLOUT）”！
        //  告诉 epoll：“等网卡缓冲区什么时候有空位了，你叫我一声，我再接着发！”
        if (!channel_->isWriting())
        {
            channel_->enableWriting();
        }
    }
}

void TcpConnection::shutdown()
{
    if (state_ == kConnected)
    {
        setState(kDisconnecting);
        loop_->runInLoop([this]()
                         { shutdownInLoop(); });
    }
}

void TcpConnection::connectEstablished()
{
    //  状态机流转：从“正在连接”变成“已连接”
    setState(kConnected);
    // 将 Channel (呼叫器) 和当前的 TcpConnection (桌子) 强绑定！
    //  作用：防止在执行 Channel 回调的瞬间，桌子突然被主线程砸掉导致野指针崩溃。
    channel_->tie(shared_from_this());
    // 开始向底层的 epoll 注册并监听“可读事件 (EPOLLIN)
    channel_->enableReading();

    if (connectionCallback_)
    {
        connectionCallback_(shared_from_this());
    }
}

void TcpConnection::connectDestroyed()
{
    if (state_ == kConnected)
    {
        setState(kDisconnected);
        channel_->disableAll();
        if (connectionCallback_)
        {
            connectionCallback_(shared_from_this());
        }
    }
    channel_->remove();
}

void TcpConnection::shutdownInLoop()
{
    if (!channel_->isWriting())
    {
        socket_->shutdownwrite();
    }
}

void TcpConnection::handleRead(Timestamp receiveTime)
{
    int saveErrno = 0;
    // 把网卡里的数据一次性全部吸进 inputBuffer_
    ssize_t n = inputBuffer_.readFd(channel_->fd(), &saveErrno);
    if (n > 0)
    {
        if (messageCallback_)
        {
            messageCallback_(shared_from_this(), &inputBuffer_, receiveTime);
        }
    }
    else if (n == 0)
    {
        // read 返回 0，在网络编程里只有一种含义 —— 客人把网线拔了（或者调了 close）
        handleClose();
    }
    else
    {
        errno = saveErrno;
        handleError();
    }
}

void TcpConnection::handleWrite()
{
    if (channel_->isWriting())
    {
        // 1. 把发送盘 (outputBuffer_) 里的剩余数据，往内核网卡里塞
        ssize_t n = ::write(channel_->fd(), outputBuffer_.peek(), outputBuffer_.readableBytes());
        // 2. 塞进去了 n 个字节，把发送盘里的游标往后推 n 步
        if (n > 0)
        {
            outputBuffer_.retrieve(n);
            // 3. 检查一下发送盘是不是彻底空了？
            if (outputBuffer_.readableBytes() == 0)
            {
                // 空了！太好了，赶紧取消监听可写事件！
                // (极其重要，如果不取消，epoll 会陷入无限的疯狂触发死循环，CPU 瞬间 100%)
                channel_->disableWriting();
                if (writeCompleteCallback_)
                {
                    std::shared_ptr<TcpConnection> guard(shared_from_this());
                    loop_->queueInLoop([this, guard]()
                                       {
                        if(writeCompleteCallback_)
                        {
                            writeCompleteCallback_(guard);
                        } });
                }
            }

            // 优雅半关闭的联动：如果业务层早就调了 shutdown，但当时数据没发完被卡住了，
            // 现在终于发完了，那就顺理成章地把底层的写端关闭掉！
            if (state_ == kDisconnecting)
            {
                shutdownInLoop();
            }
        }
    }
}

void TcpConnection::handleClose()
{
    setState(kDisconnected);
    channel_->disableAll();

    std::shared_ptr<TcpConnection> guardThis(shared_from_this());
    if (connectionCallback_)
    {
        connectionCallback_(guardThis);
    }
    if (closeCallback_)
    {
        closeCallback_(guardThis);
    }
}

void TcpConnection::handleError()
{
    LOG_ERROR("TcpConection::hanleError name:%s - SO_ERROR:%d", name_.c_str(), errno);
}
