# UnixShare — 基于多线程的文件共享系统

## 项目简介

UnixShare 是一个基于 Linux 平台、采用 C++17 开发的多用户文件共享系统。项目采用 TCP 客户端与服务器架构，结合线程池、epoll I/O 多路复用和 sendfile 零拷贝技术，实现多客户端并发访问与文件传输。

## 主要功能

- TCP 客户端与服务器通信
- 共享文件列表查询与文件下载
- 多客户端并发访问
- 实时下载进度与传输速度显示
- 基于线程池的并发任务调度
- epoll 网络事件管理
- sendfile 零拷贝文件传输
- 连接超时管理与服务器优雅退出
- 线程安全日志与异常处理
- 自动化系统测试

## 系统架构

```mermaid
flowchart TD
    A[客户端 A] --> D[TCP Server]
    B[客户端 B] --> D
    C[客户端 C] --> D
    D --> E[epoll 事件循环]
    E --> F[任务队列]
    F --> G1[工作线程 1]
    F --> G2[工作线程 2]
    F --> G3[工作线程 3]
    F --> G4[工作线程 4]
    G1 --> H[文件管理模块]
    G2 --> H
    G3 --> H
    G4 --> H
    H --> I[sendfile 文件传输]
```

服务器通过 epoll 管理客户端连接及命令接收，将完整请求提交至线程池。工作线程通过互斥锁和条件变量协同访问任务队列，完成请求处理与文件传输。

## 技术栈

| 技术 | 应用场景 |
| --- | --- |
| C++17 | 系统开发 |
| TCP Socket | 客户端与服务器通信 |
| POSIX I/O | 文件访问与数据写入 |
| std::thread | 多线程任务执行 |
| std::mutex | 共享资源访问控制 |
| std::condition_variable | 工作线程等待与唤醒 |
| Thread Pool | 并发任务调度 |
| epoll | I/O 多路复用 |
| sendfile | 零拷贝文件传输 |
| signalfd | 系统信号处理 |
| RAII | 文件描述符资源管理 |
| GNU Make | 自动化构建 |
| Python 3 | 自动化测试 |

## 开发环境

| 项目 | 环境 |
| --- | --- |
| 操作系统 | WSL2 Ubuntu |
| 开发语言 | C++17 |
| 编译器 | G++ |
| 构建工具 | GNU Make |
| 开发工具 | Visual Studio Code |
| 版本管理 | Git / GitHub |
| 测试工具 | Python 3、strace |

## 项目结构

```text
UnixDev/
├── examples/                      # UNIX 系统编程学习示例
├── include/
│   └── unixshare/
│       ├── net.hpp                # 网络通信接口
│       ├── file_manager.hpp       # 文件管理接口
│       └── thread_pool.hpp        # 线程池接口
├── src/
│   ├── client/
│   │   └── main.cpp               # 客户端程序
│   ├── server/
│   │   ├── main.cpp               # 服务器程序
│   │   └── thread_pool.cpp        # 线程池实现
│   └── common/
│       ├── net.cpp                # 网络通信实现
│       └── file_manager.cpp       # 文件管理实现
├── tests/
│   ├── concurrent_clients.py      # 多线程并发测试
│   ├── epoll_clients.py           # epoll 与超时测试
│   └── integration_test.py        # 系统集成测试
├── docs/                          # 项目文档
├── shared_files/                  # 共享文件目录
├── downloads/                     # 下载文件目录
├── build/                         # 编译产物
├── Makefile
├── .gitignore
└── README.md
```

## 快速开始

### 1. 获取源码

```bash
git clone https://github.com/zqq-tech/UnixDev.git

cd UnixDev
```

### 2. 编译项目

```bash
make
```

编译生成的可执行文件：

```text
build/unixshare/server
build/unixshare/client
```

清理编译产物：

```bash
make clean
```

### 3. 启动服务器

创建测试文件：

```bash
mkdir -p shared_files

echo "Hello, UnixShare!" > shared_files/hello.txt
```

运行服务器：

```bash
./build/unixshare/server
```

服务器默认配置：

| 参数 | 默认值 |
| --- | --- |
| 监听地址 | 127.0.0.1 |
| 监听端口 | 19090 |
| 工作线程数量 | 4 |
| 最大待接收命令连接数 | 256 |
| 最大等待任务数量 | 64 |
| 命令接收期限 | 15 秒 |
| 单次发送操作超时 | 15 秒 |

### 4. 启动客户端

在另一个终端中运行：

```bash
./build/unixshare/client
```

客户端交互菜单：

```text
==================================
     UnixShare 文件共享系统
==================================
服务器：127.0.0.1:19090
----------------------------------
1. 测试服务器连接
2. 查看共享文件
3. 下载指定文件
0. 退出系统
----------------------------------
请选择功能：
```

### 5. 命令行模式

测试服务器连接：

```bash
./build/unixshare/client ping
```

查看共享文件：

```bash
./build/unixshare/client list
```

下载指定文件：

```bash
./build/unixshare/client get hello.txt
```

启用限速演示模式：

```bash
./build/unixshare/client --demo
```

下载文件保存在 `downloads/` 目录下。

## 通信协议

客户端与服务器采用文本命令和定长数据相结合的通信协议。
每个 TCP 连接处理一条请求。

| 客户端请求 | 功能 | 服务器响应 |
| --- | --- | --- |
| PING | 连接检测 | PONG |
| LIST | 查询文件列表 | OK 长度 + 文件列表 |
| GET filename | 下载指定文件 | OK 长度 + 文件内容 |
| 非法请求 | 异常处理 | ERR 错误信息 |

服务器通过响应头声明数据长度，客户端根据长度接收完整数据。

## 核心模块

### 网络通信模块

基于 TCP Socket 实现连接建立、命令传输与数据收发，
处理短读、短写及系统调用中断。

### 线程池模块

采用生产者—消费者模型管理并发任务。
主线程负责提交任务，工作线程通过任务队列获取并执行任务。
使用互斥锁保证共享资源访问安全，通过条件变量实现线程等待与唤醒。

### epoll 事件管理模块

采用水平触发模式管理客户端连接和 I/O 就绪事件。
主线程以非阻塞方式接收客户端命令，并将完整请求分发至线程池。

### 文件传输模块

使用 sendfile 系统调用完成文件内容传输，
减少用户空间的数据拷贝。
通过文件名校验、符号链接限制和文件属性检查约束共享文件访问范围。

### 客户端模块

提供交互式菜单与命令行操作方式，
支持文件查询、下载、实时进度显示及平均传输速度统计。

### 连接与资源管理

通过连接期限与 Socket 发送超时管理客户端连接，
使用 signalfd 处理退出信号，
通过 RAII 管理文件描述符生命周期。

## 系统测试

### 多线程并发测试

启动服务器后执行：

```bash
python3 tests/concurrent_clients.py
```

### epoll 并发与超时测试

```bash
python3 tests/epoll_clients.py
```

### 系统集成测试

停止手动启动的服务器后执行：

```bash
python3 tests/integration_test.py
```

集成测试覆盖：

- TCP 连接与请求响应
- 文件列表查询
- 文本、二进制及空文件下载
- SHA-256 文件完整性验证
- 多客户端并发下载
- 文件重复下载保护
- 非法文件路径检查
- 超长命令与异常请求处理
- epoll 事件管理
- 连接超时与服务器优雅退出

### 系统调用追踪

```bash
strace -f \
    -e trace=epoll_create1,epoll_ctl,epoll_wait,sendfile \
    ./build/unixshare/server
```
