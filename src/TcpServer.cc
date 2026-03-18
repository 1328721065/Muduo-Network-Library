#include "TcpServer.h"
#include "TcpConnection.h"
#include "Logger.h"
#include "sys/socket.h"
#include "Buffer.h"
#include "Timestamp.h"
#include "Logger.h"
static void defaultConnectionCallback(const std::shared_ptr<TcpConnection> &conn)
{
}

static void defaultMessageCallback(const std::shared_ptr<TcpConnection> &conn, Buffer *buf, Timestamp time)
{
    // 极其致命的保命符！
    // 既然业务层没有设置自己的消息处理函数，说明它根本不关心客人发了什么。
    // 那我们就必须强行把盘子里的数据全部倒进垃圾桶，把读下游标拨到最后！
    // 否则这些未处理的数据会把内存彻底撑爆！
    buf->retrieveAll();
}
TcpServer::TcpServer(EventLoop *loop, const InetAddress &listenAddr, const std::string &name, Option option)
    : loop_(loop), ipPort_(listenAddr.toIpPort()), name_(name), acceptor_(new Acceptor(loop, listenAddr, option == kReusePort)), threadPool_(new EventLoopThreadPool(loop, name_)), connectionCallback_(defaultConnectionCallback), messageCallback_(defaultMessageCallback), nextConnId_(1), started_(0)
{
    // 老板把自己的专属派单函数（newConnection），变成一个回调小纸条，强行塞进接待员的口袋里。
    acceptor_->setNewConnectionCallback([this](int sockfd, const InetAddress &peerAddr)
                                        { this->newConnection(sockfd, peerAddr); });
}

TcpServer::TcpServer()
{
    for (auto &item : connections_)
    {
        // 拿一个局部的智能指针 conn，把这张桌子接管过来（此时引用计数 +1）
        std::shared_ptr<TcpConnection> &conn(item.second);
        // Map 里的那份智能指针被释放，引用计数 -1，只剩下刚才拿到的局部变量 conn
        item.second.reset();
        // 这里必须传 conn 进去，用闭包死死保住它的命，直到服务员彻底执行完 connectDestroyed
        conn->getloop()->runInLoop([conn]()
                                   { conn->connectDestroyed(); });
    }
}

void TcpServer::setThreadNum(int numThreads)
{
    threadPool_->setThreadNum(numThreads);
}

void TcpServer::start()
{
    // 极其严谨的原子操作：started_ 初始是 0。
    // started_++ 会先返回 0（此时进入 if），然后自身变成 1。
    // 如果有哪个业务程序员脑子抽风，连续调了两次 server.start()，第二次就会因为 started_ 是 1 而被直接挡在门外！
    // 完美防止了服务器被重复启动引发的灭顶之灾。
    if (started_++ == 0)
    {
        threadPool_->start(threadInitCallback_);
        loop_->runInLoop([this]()
                         { this->acceptor_->listen(); });
    }
}

// 核心逻辑 1：大老板亲自接待新客人（由 Acceptor 在底层监听到新连接后触发）
// 这个函数一定是在大老板自己的专属线程（MainLoop）里执行的！
void TcpServer::newConnection(int sockfd, const InetAddress &peerAddr)
{
    // 负载均衡：老板向包工头要一个最闲的后台服务员（SubLoop）
    EventLoop *ioLoop = threadPool_->getNextLoop();
    // 给这张新桌子取个独一无二的名字
    char buf[64];
    snprintf(buf, sizeof(buf), "-%s#%d", ipPort_.c_str(), nextConnId_);
    ++nextConnId_;
    std::string connName = name_ + buf;

    // 获取本地的地址信息
    // InetAddress localAddr(sockets::getLocalAddr(sockfd));
    InetAddress localAddr(8080);
    // 打造这张名为 TcpConnection 的大桌子
    std::shared_ptr<TcpConnection> conn(new TcpConnection(ioLoop, connName, sockfd, localAddr, peerAddr));

    // 把这张新桌子登记到自己的花名册（Map）里
    connections_[connName] = conn;
    // 这些 callback_ 都是业务程序员通过 TcpServer 传进来的
    conn->setConnctionCallback(connectionCallback_);
    conn->setMessageCallback(messageCallback_);
    conn->setWriteCallback(writeCallback_);

    // 老板告诉桌子：“等你哪天被客人掀翻了，记得按照这个纸条上的方法通知我一声！”
    conn->setCloseCallback([this](const std::shared_ptr<TcpConnection> &conn)
                           { this->removeConnection(conn); });

    // 老板把桌子造好了，但他绝不会自己去干脏活。
    // 他写了张纸条，塞进那个专属服务员 (ioLoop) 的信箱里：“去监听读事件”
    ioLoop->runInLoop([conn]()
                      { conn->connectEstablished(); });
}

// 由 TcpConnection 的 handleClose 触发
void TcpServer::removeConnection(const std::shared_ptr<TcpConnection> &conn)
{
    loop_->runInLoop([this, conn]()
                     { this->removeConnectionInLoop(conn); });
}

// 核心逻辑 :老板亲手在花名册上划掉名字，并下达最后的清场指令
// 极其关键：这个函数一定是在老板的主线程（MainLoop）里执行的！
void TcpServer::removeConnectionInLoop(const std::shared_ptr<TcpConnection> &conn)
{
    LOG_INFO("TcpServer::removeConnectionInLoop [%s] - connection %s\n", name_.c_str(), conn->name().c_str());

    // 1. 老板拿出花名册，无情地把这张桌子的记录抹除
    // 此时，这张桌子的引用计数 -1。它现在唯一的保命符，就是传进来的那个 conn 参数了。
    connections_.erase(conn->name());

    // 2. 老板拿到当年负责伺候这张桌子的那个服务员
    EventLoop *ioloop = conn->getloop();

    // 3. 从 epoll 注销
    ioloop->queueInLoop([conn]()
                        { conn->connectDestroyed(); });
}
