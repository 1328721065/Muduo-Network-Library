#include "EventLoopThreadPool.h"
#include "EventLoopThread.h"
#include "EventLoop.h"
EventLoopThreadPool::EventLoopThreadPool(EventLoop *baseloop, const std::string &nameArg)
    : baseloop_(baseloop), name_(nameArg), started_(false), numThreads_(0), next_(0)
{
}

EventLoopThreadPool::~EventLoopThreadPool()
{
    // 为什么啥都不写？不会内存泄漏吗？
    // 绝对不会！因为 threads_ 里面装的是 std::unique_ptr。
    // 当ThreadPool被销毁时，vector 会自动销毁里面的所有 unique_ptr。
    // unique_ptr 销毁时，会自动调用 EventLoopThread 的析构函数。
    // 而我们在上一节写的 EventLoopThread 析构函数里，已经完美地写好了 quit() 和 join()！
    // 这一环扣一环的自动清理，就是现代 C++ RAII 机制的终极艺术！
}

void EventLoopThreadPool::start(const ThreadInitCallbcak &cb)
{
    started_ = true;
    for (int i = 0; i < numThreads_; ++i)
    {
        char buf[name_.size() + 32];
        snprintf(buf, sizeof(buf), "%s%d", name_.c_str(), i);

        // 造出一个新的服务员
        EventLoopThread *t = new EventLoopThread(cb, buf);
        // 把他装进智能指针的花名册里
        threads_.push_back(std::unique_ptr<EventLoopThread>(t));

        // t->startLoop() 内部会阻塞等待，直到新线程里的 EventLoop 真正创建完毕才返回！
        loops_.push_back(t->startLoop());
    }
    if (numThreads_ == 0 && cb)
    {
        cb(baseloop_);
    }
}

EventLoop *EventLoopThreadPool::getNextLoop()
{
    // 默认先把老板自己推出去（应对单线程模式）
    EventLoop *loop = baseloop_;

    // 多线程模式
    if (loops_.empty())
    {
        loop = loops_[next_];
        ++next_;
        if (next_ >= loops_.size())
        {
            next_ = 0;
        }
    }
    return loop;
}

std::vector<EventLoop *> EventLoopThreadPool::getAllLoops()
{
    if (loops_.empty())
    {
        return std::vector<EventLoop *>(1, baseloop_);
    }
    else
    {
        return loops_;
    }
}
