#pragma once
#include <functional>
#include <memory>
class Buffer;
class TcpConnection;
class Timestamp;
class EventLoop;
// 当由于各种原因（如每次轮询前）需要初始化底层线程时调用的回调
using ThreadInitCallback = std::function<void(EventLoop *)>;
// 当有新连接到来、或者连接断开时，老板会触发这个回调通知开发者
using ConnectionCallback = std::function<void(const std::shared_ptr<TcpConnection> &)>;
// 当客户端发来消息（可读事件）时，老板会触发这个回调，把数据交给开发者处理
using MessageCallback = std::function<void(const std::shared_ptr<TcpConnection> &, Buffer *, Timestamp)>;
// 当发给客户端的消息彻底写完时，触发这个回调
using WriteCompleteCallback = std::function<void(const std::shared_ptr<TcpConnection> &)>;
// 内部使用的关闭回调
using CloseCallback = std::function<void(const std::shared_ptr<TcpConnection> &)>;
using HighWaterMarkCallback = std::function<void(const std::shared_ptr<TcpConnection> &, size_t)>;