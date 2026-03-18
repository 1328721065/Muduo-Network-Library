#pragma once
#include <functional>
#include <atomic>
#include <memory>
#include <mutex>
#include "noncopyable.h"
#include "Timestamp.h"
#include "CurrentThread.h"
class Poller;
class Channel;
class EventLoop : noncopyable
{
public:
    using Functor = std::function<void()>;

    EventLoop();
    ~EventLoop();

    void loop(); // 开启事件循环
    void quit(); // 退出事件循环

    // 2. 获取当前循环的时间点
    Timestamp pollReturnTime() const { return pollReturnTime_; }

    // 在当前 loop 中执行任务 cb
    void runInLoop(Functor cb);
    // 把任务 cb 放入队列，唤醒 loop 所在的线程，执行 cb
    void queueInLoop(Functor cb);
    // 用来唤醒 loop 所在的线程
    void wakeup();

    void updateChannel(Channel *channel);
    void removeChannel(Channel *channel);
    bool hasChannel(Channel *channel);

    // 5. 判断当前线程是否就是创建这个 EventLoop 的那个线程
    bool isInLoopThread() const { return threadId_ == CurrentThread::tid(); }

private:
    // 专门给 eventfd 绑定的可读回调函数
    void handleRead();
    // 执行上层由于跨线程强行塞进来的任务队列
    void doPendingFunctors();

private:
    using ChannelList = std::vector<Channel *>;
    std::atomic_bool looping_; // 标志：当前是否正在循环中
    std::atomic_bool quit_;    // 标志：是否已经要求退出循环

    const pid_t threadId_; // 记录EventLoop 被创建时的线程 ID

    Timestamp pollReturnTime_; // 记录每次底层 epoll_wait 返回的时间点

    std::unique_ptr<Poller> poller_; // 负责和底层系统要数据

    int wakeupfd_; // 底层通过向这个fd写数据来唤醒subLoop阻塞的epoll_wait
    std::unique_ptr<Channel> wakeupChannel;

    ChannelList activeChannels_;    // 存放 Poller 汇报回来的、真实发生了事件
    Channel *currentActiveChannel_; // 指向目前正在处理的那个 Channel

    std::atomic_bool callingPendingFunctors_; // 标识：当前是否正在处理任务队列中的函数
    // 存放其他线程交过来的任务
    std::vector<Functor> pendingFunctors_;
    // 因为会有多个其他线程同时往 pendingFunctors_ 里塞任务，所以必须加锁保护！
    std::mutex mutex_;
};