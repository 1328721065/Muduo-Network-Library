#pragma once
#include <vector>
#include "noncopyable.h"
#include <string>
/**
 * 网络库底层的应用层缓冲区（非阻塞 I/O 必备神器）
 * 核心结构：[Prependable] [Readable] [Writable]
 * |           |          |
 * 0     readerIndex  writerIndex
 */
// 预留区（Prependable bytes）：在内存最前面，默认8字节。这是为了将来如果你要在发送的数据前面加个“报文长度头”，可以直接填在这里，避免了整个数据的内存拷贝。

// 可读区（Readable bytes）：夹在readerIndex_和writerIndex_之间。这里存放的是已经从网络上收下来、但业务代码还没拿走处理的真实数据。

// 可写区（Writable bytes）：writerIndex_到这块内存的末尾。这里是一片荒芜的空地，留给下一次从网络上读新数据进来时填补。
class Buffer : noncopyable
{
public:
    static const size_t kCheapPrepend = 8;   // 头部预留 8 字节大小
    static const size_t kInitialSize = 1024; // 缓冲区初始可写大小 1KB

    explicit Buffer(size_t initialSize = kInitialSize)
        : buffer_(kCheapPrepend + initialSize), readerIndex_(kCheapPrepend), writeIndex_(kCheapPrepend)
    {
    }
    ~Buffer() {}

    size_t readableBytes() const { return writeIndex_ - readerIndex_; }
    size_t writableBytes() const { return buffer_.size() - writeIndex_; }
    size_t prependableBytes() const { return readerIndex_; } // 前面空出了多大的预留区？

    const char *peek() const { return begin() + readerIndex_; }

    // 业务层读走了len长度的数据，移动 readerIndex_
    void retrieve(size_t len)
    {
        if (len < readableBytes())
        {
            readerIndex_ += len;
        }
        else
        {
            retrieveAll();
        }
    }
    // 暴力清空重置
    void retrieveAll()
    {
        readerIndex_ = kCheapPrepend;
        writeIndex_ = kCheapPrepend;
    }
    // 极其常用的业务接口：把缓冲区的可读数据，全部转化成 string 拿出来，并清空缓冲区
    std::string retrieveAllAsString()
    {
        return retriveveAsString(readerIndex_);
    }
    // 取出指定长度的数据转成 string
    std::string retriveveAsString(size_t len)
    {
        std::string result(peek(), len);
        retrieve(len);
        return result;
    }
    // 确保可写空间足够，如果不够就内部腾挪或者触发 vector 扩容
    void ensureWritableBytes(size_t len)
    {
        if (writableBytes() < len)
        {
            makeSpace(len);
        }
    }

    // 往可写区追加数据
    void append(const char *data, size_t len)
    {
        ensureWritableBytes(len);
        std::copy(data, data + len, beginWrite());
        writeIndex_ += len;
    }
    // 追加 string
    void append(const std::string &str)
    {
        append(str.data(), str.size());
    }

    // 返回当前可写区的起始内存地址
    char *beginWrite() { return begin() + writeIndex_; }
    const char *beginWrite() const { return begin() + writeIndex_; }

    // 从底层的 fd 直接读取数据塞进 Buffer 里
    ssize_t readFd(int fd, int *saveErrno);
    // 把 Buffer 里的数据直接灌入底层的 fd
    ssize_t writeFd(int fd, int *saveErrno);

private:
    // buffer_.begin()：拿到高级的迭代器对象。
    // *buffer_.begin()：通过解引用，越过迭代器的重重包装，直接摸到了 vector 内部连续内存块上的第 0 个字符实体（char&）。
    // &(*buffer_.begin())：摸到了真实的字符实体，直接取它的物理内存地址。此时拿到的就是一个没有任何附加属性的纯粹的 char* 裸指针！
    // 迭代器！=裸指针
    char *begin()
    {
        return buffer_.data(); // 代替&*buffer_.begin();
    }
    const char *begin() const { return buffer_.data(); }

    void makeSpace(size_t len)
    {
        if (writableBytes() + prependableBytes() < len + kCheapPrepend)
        {
            buffer_.resize(len + writeIndex_);
        }
        else
        {
            size_t readable = readableBytes();
            std::copy(begin() + readerIndex_, begin() + writeIndex_, begin() + kCheapPrepend);
            readerIndex_ = kCheapPrepend;
            writeIndex_ = readerIndex_ + readable;
        }
    }

    std::vector<char> buffer_;
    size_t readerIndex_; // 读游标
    size_t writeIndex_;  // 写游标
};