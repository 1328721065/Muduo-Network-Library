#include <mymuduo/TcpServer.h>
#include <string>
#include <mymuduo/EventLoop.h>
#include <mymuduo/TcpConnection.h>
#include <mymuduo/Logger.h>
#include <memory>
#include <iostream>
class EochServer
{
public:
    EochServer(EventLoop *loop, const InetAddress &addr, const std::string name)
        : loop_(loop), server_(loop, addr, name)
    {
        // 1.注册回调函数
        server_.setConnctionCallback([this](const std::shared_ptr<TcpConnection> &conn)
                                     { onConnection(conn); });

        // 2. 注册收到消息时的回调
        server_.setMessageCallback([this](const std::shared_ptr<TcpConnection> &conn, Buffer *buf, Timestamp time)
                                   { onMessage(conn, buf, time); });

        server_.setThreadNum(3);
    }

    void start()
    {
        server_.start();
    }

private:
    void onConnection(const std::shared_ptr<TcpConnection> &conn)
    {
        if (conn->connected())
        {
            LOG_INFO("Connection UP : %s", conn->peerAddress().toIpPort().c_str());
        }
        else
        {
            LOG_INFO("Connection DOWN : %s", conn->peerAddress().toIpPort().c_str());
        }
    }
    // 可读事件触发时的回调函数
    void onMessage(const std::shared_ptr<TcpConnection> &conn, Buffer *buf, Timestamp time)
    {
        std::string msg = buf->retrieveAllAsString();
        LOG_INFO("Received %d bytes from %s,data :%s", (int)msg.size(), conn->peerAddress().toIpPort().c_str(), msg.c_str());
        conn->send(msg);
    }
    EventLoop *loop_;
    TcpServer server_;
};

int main()
{
    LOG_INFO("EchoServer starting...");

    // 负责执行 epoll_wait 监听新连接
    EventLoop baseloop;
    // 配置服务器监听地址
    InetAddress addr(8080);
    // 创建服务器对象
    EochServer server(&baseloop, addr, "EchoServer");
    server.start();
    baseloop.loop();

    return 0;
}