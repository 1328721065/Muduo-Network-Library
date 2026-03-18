#pragma once
#include "noncopyable.h"
#include <memory>
#include <string>
#include <atomic>
#include "InetAddress.h"
#include "Callbacks.h"
#include "Buffer.h"

class Channel;
class EventLoop;
class Socket;

// 1.CRTP(奇异递归模板模式):让父类在编译期就能在内部知道“真正继承我的是哪个子类”，从而在父类内部可以安全地把指针强转回子类类型。
// 2.std::enable_shared_from_this,如下
class TcpConnection : noncopyable,
                      public std::enable_shared_from_this<TcpConnection>
{
public:
    TcpConnection(EventLoop *loop, const std::string &name, int sockfd, const InetAddress &localAddr, const InetAddress &peerAddr);
    ~TcpConnection();

    EventLoop *getloop() const { return loop_; }
    const std::string &name() const { return name_; }
    const InetAddress &localAddress() { return localAddr_; }
    const InetAddress &peerAddress() { return peerAddr_; }

    bool connected() const { return state_ == kConnected; }
    bool disconnected() const { return state_ == kDisconnected; }

    // 发数据。注意：为了极致性能，这里可能不会立刻发完，而是先存到输出盘(Buffer)里
    void send(const std::string &message);
    // 半关闭。只关闭写端，等读端关闭再彻底销毁
    void shutdown();

    void setConnctionCallback(const ConnectionCallback &cb) { connectionCallback_ = cb; }
    void setMessageCallback(const MessageCallback &cb) { messageCallback_ = cb; }
    void setWriteCallback(const WriteCompleteCallback &cb) { writeCompleteCallback_ = cb; }
    void setCloseCallback(const CloseCallback &cb) { closeCallback_ = cb; }

    // 建立连接时调用
    void connectEstablished();
    // 销毁连接时调用
    void connectDestroyed();

private:
    enum StateE
    {
        kDisconnected,
        kConnecting,
        kConnected,
        kDisconnecting
    };

    void setState(StateE state) { state_ = state; }

    // 当底层的 socket 发生可读、可写、挂断、错误时，Channel 会触发这四个函数
    void handleRead(Timestamp receiveTime); // 处理读事件
    void handleWrite();                     // 处理写事件
    void handleClose();                     // 处理连接关闭
    void handleError();                     // 处理连接错误

    void sendInloop(const std::string &message);
    void shutdownInLoop();

    EventLoop *loop_;        // 专属服务员（绝对不是智能指针，因为服务员不属于桌子）
    const std::string name_; // 桌号（比如 "Conn-1"）
    std::atomic_int state_;  // 当前状态
    bool reading_;           // 是否正在监听读事件的标志位

    std::unique_ptr<Socket> socket_;   // 底层物理连接的封印（离开作用域自动关闭 fd）
    std::unique_ptr<Channel> channel_; // 专属呼叫器（离开作用域自动从 epoll 上摘除）

    const InetAddress localAddr_; // 本店地址
    const InetAddress peerAddr_;  // 客人地址

    ConnectionCallback connectionCallback_;       // 连接建立/断开时的回调
    MessageCallback messageCallback_;             // 收到消息时的回调
    WriteCompleteCallback writeCompleteCallback_; // 消息彻底发送完成时的回调
    CloseCallback closeCallback_;                 // 内部使用的关闭回调（通知 TcpServer 把自己从 Map 中删掉）

    size_t highWaterMark_;

    Buffer inputBuffer_;  // 接收盘：用来接收底层 socket 涌进来的数据
    Buffer outputBuffer_; // 发送盘：用来暂存还没来得及发完的数据
};

// std::enable_shared_from_this
//  只要你继承了这个类，编译器就会悄悄在 TcpConnection 肚子里塞入一个极其隐秘的成员变量：一个 std::weak_ptr（弱引用指针）。
//  这个机制的运作流程是这样的：
//  当老板在外面用 std::make_shared 创造你的时候，那个【原配控制块】会极其聪明地顺手把内部的那个 weak_ptr 给初始化好，让它暗中观察着这个原配控制块。
//  当你在类内部需要把自己交出去时，绝不能再用 shared_ptr(this)，而是调用父类提供的神级接口：shared_from_this()！
//  shared_from_this() 会去检查肚子里那个 weak_ptr，顺藤摸瓜找到外面的【原配控制块】，然后安全地把引用计数从 1 变成 2，并返回一个合法的 shared_ptr！
//  继承了 enable_shared_from_this 的对象，绝对不能在栈上创建，也绝对不能直接 new 出来当裸指针用！它必须、且只能通过 std::shared_ptr 来接管生命周期！
// TcpConnection conn; conn.handleRead(); // 栈上对象
// 在里面调用 shared_from_this() 的瞬间，程序会直接抛出 std::bad_weak_ptr 异常崩溃。因为外面根本没有【原配控制块】去初始化肚子里的 weak_ptr！