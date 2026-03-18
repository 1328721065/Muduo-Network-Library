#include "EPollPoller.h"
#include "Logger.h"
#include <unistd.h>
#include "Channel.h"
#include <string.h>
// 定义 Channel 的三种状态，对应 Channel::index_
const int kNew = -1;    // 崭新的 Channel，从来没被 epoll 关注过
const int kAdded = 1;   // 已经在 epoll 监控名单里了
const int kDeleted = 2; // 曾经在名单里，但现在被暂时拿掉了（并没有销毁）

EPollPoller::EPollPoller(EventLoop *loop)
    : Poller(loop), epollfd_(::epoll_create1(EPOLL_CLOEXEC)), events_(kInitEventListSize)
{
    if (epollfd_ < 0)
    {
        LOG_FATAL("epoll_create error:%d \n", errno);
    }
}

EPollPoller::~EPollPoller()
{
    ::close(epollfd_);
}

Timestamp EPollPoller::poll(int timeoutMs, ChannelList *activeChannnels)
{
    //__FUNCTION__（或者 __func__）会自动替换成当前的函数名,C++提供的一个非常方便的内置宏
    LOG_INFO("func= %s => fd total count:%zu\n", __FUNCTION__, channels_.size());
    // 参数1: 监控室的钥匙 epollfd_
    // 参数2: 接收活跃事件的底层数组的首地址。&*events_.begin() 是获取 vector 底层原始数组指针的标准写法
    // 参数3: 我们最多能接收多少个事件（也就是当前 vector 的容量）
    // 参数4: 超时时间
    int numEvents = ::epoll_wait(epollfd_, &(*events_.begin()), static_cast<int>(channels_.size()), timeoutMs);
    // errno 是 Linux 系统的全局错误码变量，保存下来防止被其他系统调用覆盖
    int saveError = errno;
    Timestamp now(Timestamp::now());

    if (numEvents > 0)
    {
        LOG_INFO("%d events happened \n", numEvents);
        fillActiveChannels(numEvents, activeChannnels);
        if (numEvents == events_.size())
        {
            events_.resize(events_.size() * 2);
        }
    }
    else if (numEvents == 0)
    {
        LOG_DEBUG("%s timeout! \n", __FUNCTION__);
    }
    else
    {
        if (saveError != EINTR)
        {
            errno = saveError;
            LOG_ERROR("EPollPoller::poll() err!");
        }
    }
    return now;
}

void EPollPoller::updateChannel(Channel *channel)
{
    const int index = channel->index();
    LOG_INFO("fd=%d,events=%d,index=%d", channel->fd(), channel->events(), channel->index());
    if (index == kNew || index == kDeleted)
    {
        if (index == kNew)
        {
            int fd = channel->fd();
            channels_[fd] = channel;
        }
        channel->set_index(kAdded);
        update(EPOLL_CTL_ADD, channel);
    }
    else
    {
        int fd = channel->fd();
        if (channel->isNoneEvent())
        {
            // 特殊情况：如果这个 Channel 突然说“我什么事件都不关心了”
            // 那我们就为了节省内核资源，把它从 epoll 的红黑树上摘下来
            update(EPOLL_CTL_DEL, channel);
            channel->set_index(kDeleted);
        }
        else
        {
            update(EPOLL_CTL_MOD, channel);
        }
    }
}

void EPollPoller::removeChannel(Channel *channel)
{
    int fd = channel->fd();
    int index = channel->index();

    LOG_INFO("func=%s => fd=%d\n", __FUNCTION__, fd);

    channels_.erase(fd);

    if (index == kAdded)
    {
        // 如果它当前还在内核的监控名单里，必须调用底层 API 把它摘下来
        update(EPOLL_CTL_DEL, channel);
    }
    channel->set_index(kNew);
}
// 负责把 events_ 数组里前 numEvents 个真的发生了事件的对象，提取并翻译成 Channel 塞进 activeChannels
void EPollPoller::fillActiveChannels(int numEvents, ChannelList *activeChannels) const
{
    for (int i = 0; i < numEvents; i++)
    {
        // 我们在update()里存进去的那个void*指针 (channel的内存地址)，现在原封不动地被内核还回来了！
        // 直接强转回来，瞬间拿到出事的Channel对象！根本不需要去查哈希表！
        Channel *channel = static_cast<Channel *>(events_[i].data.ptr);
        int fd = channel->fd();
        // 问内核：这个Channel到底发生了什么事？把它记到Channel的revents_变量里
        channel->set_revents(events_[i].events);
        activeChannels->push_back(channel);
    }
}

void EPollPoller::update(int operation, Channel *channel)
{
    epoll_event event;
    bzero(&event, sizeof(event));
    event.events = channel->events();
    event.data.ptr = channel;
    int fd = channel->fd();
    if (::epoll_ctl(epollfd_, operation, fd, &event) < 0)
    {
        if (operation == EPOLL_CTL_DEL)
            LOG_ERROR("epoll_ctl op=%d fd=%d\n", operation, fd);
    }
}
