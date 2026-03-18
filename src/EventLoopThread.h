#pragma once
#include "noncopyable.h"
#include <functional>
#include "Thread.h"
#include <mutex>
#include <condition_variable>
class EventLoop;

class EventLoopThread : noncopyable
{
public:
    using ThreadInitCallback = std::function<void(EventLoop *)>;

    EventLoopThread(const ThreadInitCallback &cb = ThreadInitCallback(),
                    const std::string &name = std::string());
    ~EventLoopThread();

    EventLoop *startLoop();

private:
    // 真正扔给底层 Thread 去执行的那个函数
    void threadFunc();

private:
    EventLoop *loop_; // 指向后台线程
    bool exiting_;    // 标志：是否正在退出
    Thread thread_;   // 底层的真正干活的物理线程

    // 主线程要等后台线程把 EventLoop 建好
    std::mutex mutex_;
    std::condition_variable cond_;

    // 线程初始化时的回调函数
    ThreadInitCallback callback_;
};