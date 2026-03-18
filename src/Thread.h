#pragma once
#include "noncopyable.h"
#include <functional>
#include <thread>
#include <memory>
#include <atomic>
class Thread : noncopyable
{
public:
    // 定义线程要执行的函数类型
    using ThreadFunc = std::function<void()>;

    // 构造函数：传入要执行的函数，以及给这个线程起个名字（默认是空字符串）
    explicit Thread(ThreadFunc func, const std::string &name = std::string());
    ~Thread();

    void start(); // 真正启动线程去干活
    void join();  // 阻塞等待线程执行完毕（回收资源）

    bool started() const { return started_; }
    pid_t tid() const { return tid_; }
    const std::string &name() const { return name_; }

    static int numCreated() { return numCreated_.load(); } // load是线程安全地获取原子变量的当前值。

private:
    // 如果构造时没传名字，就自动给它起个名字
    void setDefaultName();

    bool started_; // 记录是否已经启动
    bool joined_;  // 记录是否已经被 join（回收）过
    // 普通的 std::thread 对象一旦创建就会立刻启动线程。
    // 用指针包着，就可以在构造Thread对象时不启动，等用户调用start()时再new出来启动！
    std::shared_ptr<std::thread> thread_;
    pid_t tid_;        // 真实的Linux底层线程 ID
    ThreadFunc func_;  // 线程真正要执行的那个业务函数
    std::string name_; // 线程的名字

    // 全局原子计数器，记录创建的线程总数。所有 Thread 对象共享。
    static std::atomic_int numCreated_;
};