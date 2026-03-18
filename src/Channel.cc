#include "Channel.h"
#include "sys/epoll.h"
#include "EventLoop.h"
#include "Logger.h"
const int Channel::kNoneEvent = 0;
const int Channel::kReadEvent = EPOLLIN | EPOLLPRI; //// EPOLLIN: 可读；EPOLLPRI: 紧急可读（带外数据）
const int Channel::kWriteEvent = EPOLLOUT;          //// EPOLLOUT: 可写

Channel::Channel(EventLoop *loop, int fd)
    : loop_(loop), fd_(fd), events_(0), revents_(0), index_(-1), tied_(false)
{
}

Channel::~Channel()
{
}

void Channel::handleEventWithGuard(Timestamp receiveTime)
{
    LOG_INFO("channel handleEvent revents:%d\n", revents_);
    // 1. 处理对端挂断事件 (HUP = Hang UP)
    // 如果发生了挂断，并且当前没有数据可读，说明连接彻底断开了
    if ((revents_ & EPOLLHUP) && !(revents_ & EPOLLIN))
    {
        closeCallback_();
    }
    if (revents_ & EPOLLERR)
    {
        // std::function重载了一个极其特殊的运算符：operator bool()
        // 返回 true：如果这个 std::function 内部装载了一个有效的动作（不管是普通函数、Lambda 表达式还是 std::bind 绑定的成员函数）。
        // 返回 false：如果这个 std::function 是空的（比如刚创建出来还没赋值，或者被显式赋值为 nullptr）。
        if (errorCallback_)
            errorCallback_();
    }
    if (revents_ & (EPOLLIN | EPOLLPRI))
    {
        if (readCallback_)
            readCallback_(receiveTime);
    }
    else
    {
        LOG_ERROR("FATAL ERROR: readCallback_ is NULL! fd=%d", fd_);
    }
    if (revents_ & EPOLLOUT)
    {
        if (writeCallback_)
            writeCallback_();
    }
}

void Channel::handleEvent(Timestamp receiveTime)
{
    LOG_INFO("====> Channel::handleEvent fd=%d, revents=%d", fd_, revents_);
    std::shared_ptr<void> guard;
    if (tied_)
    {
        guard = tie_.lock();
        // 如果 guard 不是空，说明对象还活着！
        // 而且在执行 handleEventWithGuard 的整个期间，
        // 因为 guard 这个 shared_ptr 的存在，对象的引用计数至少是 1，
        // 绝对不可能被其他线程偷偷销毁！非常安全！
        // 如果 guard 是空的，说明对象已经死了，那默默离开，防止崩溃
        if (guard)
        {
            handleEventWithGuard(receiveTime);
        }
    }
    else
    {
        // 如果没开启绑定模式，就按老规矩直接裸奔执行
        handleEventWithGuard(receiveTime);
    }
}

void Channel::tie(const std::shared_ptr<void> &obj)
{
    tie_ = obj;
    tied_ = true;
}
// 删除通道
void Channel::remove()
{
    loop_->removeChannel(this);
}
// 更新通道
void Channel::update()
{
    // 当 Channel 改变了自己关心的事件后，必须去更新登记册
    loop_->updateChannel(this);
}
