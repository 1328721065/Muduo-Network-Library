#pragma once
#include "Poller.h"
#include "Timestamp.h"
#include <vector>
#include "sys/epoll.h"
class EPollPoller : public Poller
{
public:
    EPollPoller(EventLoop *loop);
    ~EPollPoller() override;
    Timestamp poll(int timeoutMs, ChannelList *activeChannnels) override;
    void updateChannel(Channel *channel) override;
    void removeChannel(Channel *channel) override;

private:
    // 当 epoll_wait 返回时，内核会把发生的事件填进 events_ 数组。
    // 这个函数负责遍历 events_ 数组，把它们转换成我们认识的 Channel，填进 activeChannels 交给上层
    void fillActiveChannels(int numEvents, ChannelList *activeChannels) const;
    // 真正调用 epoll_ctl 和内核打交道的底层接口
    void update(int operation, Channel *channel);

private:
    static const int kInitEventListSize = 16;
    using EventList = std::vector<epoll_event>;
    int epollfd_; // epoll_create 创建出来的那个专属于epoll的文件描述符
    EventList events_;
};

// struct epoll_event {
//     uint32_t     events; /* 发生的事件类型，比如可读 (EPOLLIN) 或可写 (EPOLLOUT) */
//     epoll_data_t data;   /* 用户数据，通常用来存放对应的文件描述符 */
// };

// typedef union epoll_data {
//     void    *ptr;  // 可以指向任意类型的数据
//     int      fd;   // 最常用：直接存放文件描述符
//     uint32_t u32;  // 存放32位整数
//     uint64_t u64;  // 存放64位整数
// } epoll_data_t;