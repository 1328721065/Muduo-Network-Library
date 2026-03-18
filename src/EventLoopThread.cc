#include "EventLoopThread.h"
#include "EventLoop.h"
EventLoopThread::EventLoopThread(const ThreadInitCallback &cb, const std::string &name)
    : loop_(nullptr), exiting_(false), mutex_(), cond_(), callback_(cb), thread_(std::bind(&EventLoopThread::threadFunc, this), name)
{
}

EventLoopThread::~EventLoopThread()
{
    exiting_ = true;
    if (loop_ != nullptr)
    {
        loop_->quit();
        thread_.join();
    }
}

EventLoop *EventLoopThread::startLoop()
{
    // 真正启动底层的物理线程！开始在后台跑 threadFunc()
    thread_.start();

    EventLoop *loop = nullptr;
    {
        std::unique_lock<std::mutex> lock(mutex_);
        while (loop_ == nullptr)
        {
            cond_.wait(lock);
        }
        loop = loop_;
    }
    return loop;
}

void EventLoopThread::threadFunc()
{
    // 在自己的栈空间上，创建一个局部的 V8 发动机！
    // 为什么不 new 出来？因为 One Loop Per Thread！
    // 只要这个函数不退出，这个局部变量就永远活着，这完美契合了线程的生命周期。
    EventLoop loop;

    if (callback_)
    {
        callback_(&loop);
    }
    {
        std::unique_lock<std::mutex> lock(mutex_);
        loop_ = &loop;
        cond_.notify_one();
    }

    // 此时这个后台线程将永远卡在 loop.loop() 里面，疯狂处理网络事件，直到有人调了 quit()。
    loop.loop();

    std::unique_lock<std::mutex> lock(mutex_);
    loop_ = nullptr;
}

// loop:
// 实体/局部变量（没星号没下划线）
// 类共享成员（有下划线）
// 临时中转站（有星号没下划线）