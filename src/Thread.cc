#include "Thread.h"
#include "CurrentThread.h"
#include <semaphore.h>
std::atomic_int Thread::numCreated_(0);

Thread::Thread(ThreadFunc func, const std::string &name)
    : started_(false), joined_(false), tid_(0), func_(std::move(func)), name_(name)
{
    setDefaultName();
}

Thread::~Thread()
{
    // 如果这个线程启动了，但是在销毁前既没有被主线程 join（等待回收），
    // 也没有被手工 detach（放养），那么按照 C++11 标准，程序会直接崩溃！
    if (started_ && !joined_)
    {
        // 既然主线程不要它了，我们就强行把它变成“孤儿线程”（放养在后台自己跑），
        // 这样即使 Thread 对象被析构了，底层的 Linux 线程依然能安全运行结束，不会拖垮整个程序。
        thread_->detach();
    }
}

void Thread::start()
{
    started_ = true;
    sem_t sem;
    sem_init(&sem, 0, 0);

    thread_ = std::shared_ptr<std::thread>(new std::thread([&]()
                                                           {
            // ========== 这里是新线程的执行空间 ==========
           // 第一件事：去内核查自己的真实 PID，存进对象里
            tid_ = CurrentThread::tid();
            //以原子操作将信号量的值加1。如果有线程正在等待该信号量（即因 sem_wait 而阻塞），则会唤醒其中一个等待线程
           sem_post(&sem);
            // 开始干核心业务逻辑
            func_(); }));

    // 必须在这里“死等”（阻塞），直到新员工敲响上面的信号量（sem_post）。
    // 这样就能百分之百保证：当 start() 函数返回时，tid_ 绝对已经拿到了真实的值！
    sem_wait(&sem);
}

void Thread::join()
{
    joined_ = true;
    // 阻塞主线程，直到这个子线程的 func_() 彻底跑完
    thread_->join();
}

void Thread::setDefaultName()
{
    int num = ++numCreated_;
    if (name_.empty())
    {
        char buf[32] = {0};
        snprintf(buf, sizeof(buf), "Thread%d", num);
        name_ = buf;
    }
}
