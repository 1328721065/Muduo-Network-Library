#pragma once
#include "noncopyable.h"
#include <functional>
#include <memory>
#include "Timestamp.h"
class EventLoop;

/**
 * Channel 理解为通道，封装了 sockfd 和其感兴趣的 event，如 EPOLLIN、EPOLLOUT 事件
 * 还绑定了 epoll 返回的具体事件
 */
class Channel : noncopyable
{
    using EventCallback = std::function<void()>;
    using ReadEventCallback = std::function<void(Timestamp)>; // 读事件需要排查网络延迟

public:
    Channel(EventLoop *loop, int fd);
    ~Channel();

    // fd得到poller通知以后，处理事件的
    void handleEvent(Timestamp receiveTime);

    void setReadCallback(ReadEventCallback cb) { readCallback_ = std::move(cb); }
    void setWriteCallback(EventCallback cb) { writeCallback_ = std::move(cb); }
    void setCloseCallback(EventCallback cb) { closeCallback_ = std::move(cb); }
    void setErrorCallback(EventCallback cb) { errorCallback_ = std::move(cb); }

    void tie(const std::shared_ptr<void> &obj);
    int fd() const { return fd_; }
    int events() const { return events_; }

    // epoll 发现有事件后，会把实际发生的事件写进这里
    void set_revents(int revt) { revents_ = revt; }

    // 返回 fd 当前的状态
    bool isNoneEvent() const { return events_ == kNoneEvent; }
    bool isWriting() const { return events_ & kWriteEvent; }
    bool isReading() const { return events_ & kReadEvent; }
    void enableReading()
    {
        events_ |= kReadEvent;
        update();
    }
    void disableReading()
    {
        events_ &= ~kReadEvent;
        update();
    }
    void enableWriting()
    {
        events_ |= kWriteEvent;
        update();
    }
    void disableWriting()
    {
        events_ &= ~kWriteEvent;
        update();
    }
    void disableAll()
    {
        events_ = kNoneEvent;
        update();
    }

    int index() { return index_; }
    void set_index(int idx) { index_ = idx; }

    EventLoop *ownerLoop() { return loop_; }
    void remove();

private:
    void update();
    void handleEventWithGuard(Timestamp receiveTime);

private:
    static const int kNoneEvent;  // 无事件
    static const int kReadEvent;  // 可读
    static const int kWriteEvent; // 可写
    EventLoop *loop_;             // Channel 归哪个 EventLoop 管
    const int fd_;                // poller监听对象
    int events_;                  // "我感兴趣的事件" (用户设置的，比如我想读数据)
    int revents_;                 // "实际发生的事件" (epoll 填写的，比如真的有数据来了)
    int index_;                   // 供底层 Poller 使用的状态索引

    std::weak_ptr<void> tie_;
    bool tied_;

    ReadEventCallback readCallback_;
    EventCallback writeCallback_;
    EventCallback closeCallback_;
    EventCallback errorCallback_;
};