#pragma once
#include "noncopyable.h"
#include "EventLoop.h"
#include "Acceptor.h"
#include "InetAddress.h"
#include "EventLoopThreadPool.h"
#include "Callbacks.h"
#include "unordered_map"
#include <functional>
#include <string>
#include <memory>
#include <atomic>
class Timestamp;
class TcpConnection;
class TcpServer : noncopyable
{
public:
    enum Option
    {
        kNoReusePort,
        kReusePort,
    };

    TcpServer(EventLoop *loop, const InetAddress &listenAddr, const std::string &name, Option option = kReusePort);
    TcpServer();

    // 设置底层要开启几个后台线程
    void setThreadNum(int numThreads);
    void setThreadInitCallback(const ThreadInitCallback &cb) { threadInitCallback_ = cb; }
    void setConnctionCallback(const ConnectionCallback &cb) { connectionCallback_ = cb; }
    void setMessageCallback(const MessageCallback &cb) { messageCallback_ = cb; }
    void setWriteCompleteCallback(const WriteCompleteCallback &cb) { writeCallback_ = cb; }

    void start();

private:
    EventLoop *loop_;          // 主线程 baseLoop
    const std::string ipPort_; // 服务器运行的端口信息
    const std::string name_;   // 服务器的名字

    // 使用 unique_ptr 完美管理生命周期
    std::unique_ptr<Acceptor> acceptor_;              // 前台接待员
    std::unique_ptr<EventLoopThreadPool> threadPool_; // 后台包工头

    std::atomic_int started_; // 记录老板是否已经喊过 start() 开业了
    ThreadInitCallback threadInitCallback_;
    ConnectionCallback connectionCallback_;
    MessageCallback messageCallback_;
    WriteCompleteCallback writeCallback_;

    // 这个函数在开业前就会被老板按在 Acceptor 身上！
    // 当 Acceptor 拿到新 fd 时，就会在底层触发这个函数。
    void newConnection(int sockfd, const InetAddress &peerAddr);
    // 客人买单走人：当一个连接彻底断开时，专门用来把客人从花名册里划掉的内部函数
    void removeConnection(const std::shared_ptr<TcpConnection> &conn);
    // 内部跨线程销毁的核心逻辑
    void removeConnectionInLoop(const std::shared_ptr<TcpConnection> &conn);
    // 递增的计数器，用来给每个连进来的客人发一个独一无二的名字（比如 "Conn-1", "Conn-2"）
    int nextConnId_;
    // 核心大本营：保存所有【正在店内就餐】的客人的 TCP 连接对象！
    // 键(Key) 是客人的名字，值(Value) 是管理这个连接的智能指针（shared_ptr）
    using ConnectionMap = std::unordered_map<std::string, std::shared_ptr<TcpConnection>>;
    ConnectionMap connections_;
};