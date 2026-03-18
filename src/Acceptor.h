#pragma once

#include "noncopyable.h"
#include <functional>
#include "Socket.h"
#include "Channel.h"
class EventLoop;
class InetAddress;

/**
 * Acceptor：前台接待员
 * 运行在 mainLoop (主线程) 中，专属职责就是监听新连接的到来，
 * 拿到新连接的 fd 后，通过回调函数把它扔给上层的 TcpServer。
 */
class Acceptor : noncopyable
{
public:
    // 定义一个“对讲机”协议：当拿到新客人的 fd 和地址时，怎么呼叫老板
    using NewConnectionCallback = std::function<void(int sockfd, const InetAddress &)>;

    // 构造函数：需要大堂经理(loop)的指针，以及要在哪个地址(listenAddr)开门迎客
    // 最后一个参数表示是否允许端口复用（应对服务器意外重启）
    Acceptor(EventLoop *loop, const InetAddress &listenAddr, bool reuseport);
    ~Acceptor();

    // 把老板给的对讲机频率设置好（由外部的 TcpServer 来注册这个回调）
    void setNewConnectionCallback(const NewConnectionCallback &cb)
    {
        newConnectionCallback_ = cb;
    }

    // 开始监听
    void listen();
    bool listenning() { return listening_; }

private:
    // 门铃响了之后的内部处理流程
    void handleRead();

    EventLoop *loop_;                             // 通常是主线程的 baseLoop
    Socket accepSocket_;                          // 监听底层的 listenfd
    Channel acceptChannel_;                       // 挂在大门上的感应门铃
    NewConnectionCallback newConnectionCallback_; // 呼叫上层老板的对讲机
    bool listening_;                              // 是否正在营业的标志
};