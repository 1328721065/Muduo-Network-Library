#include "EventLoop.h"
#include "Logger.h"
#include "Poller.h"
#include "Channel.h"
#include <sys/eventfd.h>
#include <unistd.h>

// 防止一个线程创建多个 EventLoop 的终极保镖 (线程局部存储)
// 当一个 EventLoop 被创建出来后，这个指针就会指向它。
__thread EventLoop *t_loopInThisThead = nullptr;
// 定义默认的 Poller 超时时间
const int kPollTimeMs = 10000;
// 专门用来向 Linux内核申请 eventfd 的独立方法
int creatEventfd()
{
    // EFD_NONBLOCK: 非阻塞； EFD_CLOEXEC: fork子进程时自动关闭
    int evtfd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (evtfd < 0)
    {
        LOG_FATAL("eventfd error:%d \n", errno);
    }
    return evtfd;
}

EventLoop::EventLoop()
    : looping_(false), quit_(false), callingPendingFunctors_(false), threadId_(CurrentThread::tid()), poller_(Poller::newDefaultPoller(this)),
      wakeupfd_(creatEventfd()), wakeupChannel(new Channel(this, wakeupfd_)), currentActiveChannel_(nullptr)
{
    LOG_DEBUG("EventLoop created %p in thread %d \n", this, threadId_);
    if (t_loopInThisThead)
    {
        LOG_FATAL("Another EventLoop %p exists in this thread %d \n", t_loopInThisThead, threadId_);
    }
    else
    {
        t_loopInThisThead = this;
    }

    // 告诉 wakeupChannel_：如果有一天底层的wakeupFd_可读了，
    // 就立刻去执行handleRead函数！
    // 要想获取一个类的非静态成员函数的地址，必须、且只能使用 &类名::函数名 的完整格式
    wakeupChannel->setReadCallback(std::bind(&EventLoop::handleRead, this));

    wakeupChannel->enableReading();
}

EventLoop::~EventLoop()
{
    wakeupChannel->disableAll();
    wakeupChannel->remove();
    ::close(wakeupfd_); // 归还内核资源
    t_loopInThisThead = nullptr;
}

void EventLoop::loop()
{
    looping_ = true;
    quit_ = false;

    LOG_INFO("EventLoop %p start looping", this);
    if (!isInLoopThread())
    {
        LOG_FATAL("EventLoop::loop() runs in wrong thread!");
    }
    while (!quit_)
    {
        activeChannels_.clear();
        // 此时，当前线程会被底层的 epoll_wait 彻底阻塞（沉睡），让出 CPU 资源。
        pollReturnTime_ = poller_->poll(kPollTimeMs, &activeChannels_);
        for (Channel *channel : activeChannels_)
        {
            currentActiveChannel_ = channel;
            // 触发相应的读、写、关闭或错误回调！这里传进去的时间戳，是刚才epoll_wait醒来的精确时间
            currentActiveChannel_->handleEvent(pollReturnTime_);
        }
        currentActiveChannel_ = nullptr;

        // 4. 处理跨线程派发过来的“私活”
        // 比如老板（主线程）刚才把服务员叫醒，往往不仅是为了网线上的数据，
        // 还因为老板往队列（pendingFunctors_）里塞了一个必须由服务员执行的函数
        doPendingFunctors();
    }
    LOG_INFO("EventLoop %p stop looping. \n", this);
    looping_ = false;
}

void EventLoop::quit()
{
    quit_ = true;
    // 情况 A：如果在自己的线程里调用 quit()，那说明自己肯定不在 epoll_wait 阻塞中（因为单线程只能一行行执行代码）。
    //        等这一轮循环执行到 while(!quit_) 处，自然就会跳出循环。
    // 情况 B：如果是别的线程调用了 quit() 想让这个 EventLoop 停下，
    //        此时这个 EventLoop 极有可能正“睡死”在 poll() 里面等网络事件！
    if (!isInLoopThread())
    {
        wakeup();
    }
}

void EventLoop::handleRead()
{
    // uint64_t是64位无符号整数，内存大小8个字节。
    uint64_t one = 1;
    // 清空内核计数器
    ssize_t n = ::read(wakeupfd_, &one, sizeof(one));
    // 检查返回字节数，不是8就说明报错
    if (n != sizeof(one))
    {
        LOG_ERROR("EventLoop::handleRead() reads %lu bytes instead of 8 \n", n);
    }
}

void EventLoop::doPendingFunctors()
{
    std::vector<Functor> functors;
    callingPendingFunctors_ = true;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        functors.swap(pendingFunctors_);
    }
    for (auto &functor : functors)
    {
        functor();
    }
    callingPendingFunctors_ = false;
}

// 要求在当前 EventLoop 中执行某个函数 cb
void EventLoop::runInLoop(Functor cb)
{
    if (isInLoopThread())
    {
        cb();
    }
    else
    {
        queueInLoop(cb);
    }
}

void EventLoop::queueInLoop(Functor cb)
{
    {
        // 可能有多个其他线程同时往这个信箱里塞纸条
        std::lock_guard<std::mutex> lock(mutex_);
        pendingFunctors_.emplace_back(cb);
    }
    // 1. 如果不是当前线程调用的，必须唤醒（因为服务员可能在睡觉）。
    // 2. 如果是当前线程调用的，但此时服务员恰好正在执行 doPendingFunctors()，
    //    说明新塞入的纸条是在这一批活儿干到一半时加进来的。为了防止下一轮循环服务员去睡觉而漏掉新纸条，
    //    我们也必须按一下铃铛，确保下一轮 epoll_wait 马上醒来！
    if (!isInLoopThread() || callingPendingFunctors_)
    {
        wakeup();
    }
}

void EventLoop::wakeup()
{
    uint64_t one = 1;
    ssize_t n = write(wakeupfd_, &one, sizeof(one));
    if (n != sizeof(one))
    {
        LOG_ERROR("EventLoop::wakeup() writes %lu bytes instead of 8 \n", n);
    }
}

void EventLoop::updateChannel(Channel *channel)
{
    poller_->updateChannel(channel);
}

void EventLoop::removeChannel(Channel *channel)
{
    poller_->removeChannel(channel);
}

bool EventLoop::hasChannel(Channel *channel)
{
    return poller_->hasChannel(channel);
}
