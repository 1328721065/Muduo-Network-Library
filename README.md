<h1 align="center">TCP 网络库</h1>

<p align="center"><strong>Muduo Network Library</strong>　·　C++ 实践 02 / 04</p>

<p align="center">
  <img alt="C++17" src="https://img.shields.io/badge/C%2B%2B17-2467A8?style=flat">
  <img alt="Linux" src="https://img.shields.io/badge/Linux-44648C?style=flat">
  <img alt="epoll" src="https://img.shields.io/badge/epoll-067E7C?style=flat">
  <img alt="Reactor" src="https://img.shields.io/badge/Reactor-6855AA?style=flat">
  <img alt="CMake" src="https://img.shields.io/badge/CMake-A75B18?style=flat">
</p>

在本地连接一个 TCP 端口，发出一行 `hello`，再读回相同的内容。这条很短的往返路径，串起了整个网络库的几个核心组件。项目参考 [Muduo](https://github.com/chenshuo/muduo) 的 Reactor 设计，用 C++17 实现了自己的共享库 `libmymuduo.so`。

## 从建立连接到收到回显

```mermaid
flowchart TB
    A["Acceptor<br/>接受新连接"] --> B["TcpServer<br/>创建连接"]
    E["EventLoop<br/>事件循环"] --> F["EPollPoller<br/>等待就绪"]
    B -->|"注册读事件"| D["Channel<br/>分发事件"]
    F -->|"返回活跃通道"| D
    D --> G["TcpConnection<br/>读取数据"]
    G --> H(["onMessage<br/>回显数据"])
    class A,B ingress
    class E,F aux
    class D,G core
    class H store
    classDef ingress fill:#E7F1FF,stroke:#669DE1,color:#103F76,stroke-width:1.4px
    classDef core fill:#E5F7F6,stroke:#42A6A4,color:#075554,stroke-width:1.4px
    classDef aux fill:#F0EDFF,stroke:#9685D9,color:#49398D,stroke-width:1.4px
    classDef store fill:#FFF1DD,stroke:#DE9B54,color:#803F0B,stroke-width:1.4px
```

左侧是建立连接的过程，右侧是事件循环。两条路径在 `Channel` 相遇。它记录套接字关心哪些事件，以及每种事件该调用哪个回调。

| 读代码时可以追踪的问题 | 从哪里开始 |
| --- | --- |
| 谁接收新连接？ | [Acceptor](src/Acceptor.cc) 接受连接，[TcpServer](src/TcpServer.cc) 创建并保存连接对象 |
| 谁发现套接字可读？ | [EventLoop](src/EventLoop.cc) 调用 [EPollPoller](src/EPollPoller.cc)，再遍历返回的活跃通道 |
| 收到的数据去哪了？ | [Channel](src/Channel.cc) 分发读事件，[TcpConnection](src/TcpConnection.cc) 把字节读入 [Buffer](src/Buffer.cc) |
| 一次没写完怎么办？ | 剩余字节进入输出缓冲区。套接字再次可写时继续发送，缓冲区清空后取消写事件监听 |

## 在 Linux 上构建

需要 C++17 编译器、CMake 和 POSIX 线程支持。代码使用 Linux 的 `epoll` 和 `eventfd`。从仓库根目录运行以下命令。

```bash
cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.10
cmake --build build --parallel
```

项目在构建文件里声明的最低 CMake 版本是 3.0。上面的兼容参数用于处理 CMake 4.1 配置时的旧策略报错，无需修改仓库文件。

[CMakeLists.txt](CMakeLists.txt) 只构建共享库。[回显示例](testserver.cc) 使用 `<mymuduo/...>` 形式的头文件路径，需要单独编译。可以在构建目录里准备头文件，无需写入系统目录。

```bash
mkdir -p build/include/mymuduo
cp src/*.h build/include/mymuduo/
g++ -std=c++17 -pthread -Ibuild/include testserver.cc \
    -Lbuild -lmymuduo -Wl,-rpath,'$ORIGIN' -o build/echo-server
./build/echo-server
```

> 仓库中的 [autobuild.sh](autobuild.sh) 会清理构建目录并用管理员权限安装头文件和库。本地查看示例时，上面的独立构建方式已足够。

## 验证回显

保持服务器运行，在另一个终端用 Python 3 连接 `127.0.0.1:8080`。客户端按发送的字节数读取，避免把一次接收误认为一条完整消息。

```bash
python3 - <<'PY'
import socket

message = b"hello, reactor\n"
with socket.create_connection(("127.0.0.1", 8080), timeout=3) as client:
    client.sendall(message)
    with client.makefile("rb") as stream:
        reply = stream.read(len(message))
    assert reply == message, reply
    print(reply.decode().strip())
PY
```

预期终端输出 `hello, reactor`。这个例子只验证一次本地收发，没有测量并发吞吐量。

## 一个值得跟踪的细节

示例调用了 `setThreadNum(3)`。不过，[getNextLoop()](src/EventLoopThreadPool.cc) 当前在 `loops_.empty()` 成立时才进入轮询分支。有工作循环时它会返回主循环，空列表时则有越界风险。

下一步可以分别用零个和三个工作线程测试，记录每条连接对应的线程 ID，检查单线程回退和多线程轮询是否符合预期。

---

[温成昊](https://github.com/1328721065)　/　[集群聊天](https://github.com/1328721065/Clustered-Chat-Server) · **网络库** · [线程池](https://github.com/1328721065/Thread-pool-Cpp) · [连接池](https://github.com/1328721065/Data-connection-pool)
