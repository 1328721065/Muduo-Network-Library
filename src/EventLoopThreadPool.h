#pragma once
#include "noncopyable.h"
#include <functional>
#include <string>
#include <vector>
#include <memory>

class EventLoop;
class EventLoopThread;
class EventLoopThreadPool : noncopyable
{
public:
    using ThreadInitCallbcak = std::function<void(EventLoop *)>;
    EventLoopThreadPool(EventLoop *baseloop, const std::string &nameArg);
    ~EventLoopThreadPool();

    // 设置线程数量
    // 注意：这个函数必须在 start() 之前调用！
    void setThreadNum(int numThreads) { numThreads_ = numThreads; }

    // 开始招人并启动
    void start(const ThreadInitCallbcak &cb = ThreadInitCallbcak());

    // 核心发牌逻辑：挑一个最闲的 EventLoop 分配出去
    // 如果没有子线程，就直接返回 baseLoop_（老板自己去服务）
    EventLoop *getNextLoop();

    // 根据某种哈希算法获取特定的 EventLoop
    std::vector<EventLoop *> getAllLoops();

    // 状态获取
    bool started() const { return started_; }
    const std::string name() const { return name_; }

private:
    EventLoop *baseloop_; // 指向主线程的那个基础 EventLoop
    std::string name_;
    bool started_;   // 是否已经启动的标志
    int numThreads_; // 计划要创建的线程数量
    int next_;
    // 存放所有超级服务员实体（使用 unique_ptr 自动管理内存生命周期）
    std::vector<std::unique_ptr<EventLoopThread>> threads_;
    // 存放所有服务员肚子里的 V8 发动机指针
    std::vector<EventLoop *> loops_;
};