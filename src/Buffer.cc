#include "Buffer.h"
#include <errno.h>
#include <sys/uio.h>
#include <unistd.h>

ssize_t Buffer::readFd(int fd, int *saveErrno)
{
    // 这 64KB 是分配在当前函数的调用栈上的， 函数一结束，这块内存瞬间自动消失，绝对不会造成任何长期的内存占用
    char extrabuf[65536] = {0};

    // 准备两个 I/O 向量 (iovec)
    // struct iovec 是 readv 专用的结构体，用来指定一块内存的起始地址和长度
    struct iovec vec[2];

    const size_t writable = writableBytes();
    // 第一块内存指向咱们 Buffer 内部的可写区
    vec[0].iov_base = begin() + writeIndex_;
    vec[0].iov_len = writable;
    // 第二块内存指向刚才在栈上白嫖的那 64KB 临时空间
    vec[1].iov_base = extrabuf;
    vec[1].iov_len = sizeof(extrabuf);

    // 如果 Buffer 自带的空间已经大于 64KB 了，
    // 那就没必要用栈上的临时空间了，直接往 Buffer 里读就行。
    // 如果 Buffer 自带空间不足 64KB，就把两块内存都拼起来给内核用。
    const int iovcnt = (writable < sizeof(extrabuf)) ? 2 : 1;

    // 发动 readv 系统调用
    const ssize_t n = ::readv(fd, vec, iovcnt);
    if (n < 0)
    {
        *saveErrno = errno;
    }
    else if (static_cast<size_t>(n) <= writable)
    {
        // 数据并不多，连第一块内存（Buffer内部）都没灌满,直接把写游标往后推 n 个字节
        writeIndex_ += n;
    }
    else
    { // 不仅灌满了第一块内存，还溢出到了栈上的 extrabuf 里！
        // 因为第一块内存已经被彻底塞满了，所以写游标直接顶到尽头
        writeIndex_ = buffer_.size();
        // 这里会调用写好的 append 函数，它内部会极其精确地触发一次vector的resize扩容，
        // 把剩下的 (n - writable) 字节安全地存下来。
        append(extrabuf, n - writable);
    }

    // 返回这次到底从网卡里榨出了多少字节的数据
    return n;
}

ssize_t Buffer::writeFd(int fd, int *saveErrno)
{
    ssize_t n = ::write(fd, peek(), readableBytes());
    if (n < 0)
    {
        *saveErrno = errno;
    }
    return n;
}
