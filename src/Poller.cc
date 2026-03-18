#include "Poller.h"
#include "Channel.h"
Poller::Poller(EventLoop *loop)
    : ownerLoop_(loop)
{
}

Poller::~Poller() = default;

bool Poller::hasChannel(Channel *channel) const
{
    auto it = channels_.find(channel->fd());
    // Linux 操作系统会“重用”文件描述符（fd），所以要加二重检验
    return it != channels_.end() && it->second == channel;
}
