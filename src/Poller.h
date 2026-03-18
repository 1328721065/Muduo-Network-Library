#pragma once
#include <vector>
#include <unordered_map>
#include "noncopyable.h"
#include "Timestamp.h"
class Channel;
class EventLoop;

/**
 * muduo 库中多路事件分发器的核心 I/O 复用模块
 */
class Poller : noncopyable
{
public:
    // 定义一个别名，代表活跃的 Channel 列表
    using ChannelList = std::vector<Channel *>;
    Poller(EventLoop *loop);
    // 虚析构函数：基类必须要有虚析构，防止内存泄漏
    virtual ~Poller();
    virtual Timestamp poll(int timeoutMs, ChannelList *activeChannels) = 0;

    // 1. 保留统一的 poll 接口，也就是真正调用 epoll_wait 的地方
    // activeChannels: 是传出参数！Poller发现活跃事件后，把它们填进这个数组交还给 EventLoop
    virtual void updateChannel(Channel *channel) = 0;
    virtual void removeChannel(Channel *channel) = 0;

    bool hasChannel(Channel *channel) const;

    // 极其重要的单例工厂方法：EventLoop 可以通过该接口获取默认的 I/O 复用的具体实现
    static Poller *newDefaultPoller(EventLoop *loop);

protected:
    // 核心花名册：记录所有注册到该Poller的 Channel
    // map 的 key 是 sockfd (网线插口)，value 是指向该 fd对应的Channel对象的指针
    using ChannelMap = std::unordered_map<int, Channel *>;
    ChannelMap channels_;

private:
    EventLoop *ownerLoop_;
};