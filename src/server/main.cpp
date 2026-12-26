#include <iostream>
#include <string>
#include <string_view>
#include <cstdio>
#include <cerrno>
#include <cstring>
#include <algorithm>
#include <filesystem>
#include <cstdint>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <chrono>
#include <utility>

#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/sendfile.h>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <netinet/in.h>

#include "unixshare/net.hpp"
#include "unixshare/file_manager.hpp"
#include "unixshare/thread_pool.hpp"

using namespace std;
using namespace unixshare;

namespace fs = filesystem;

using Clock = chrono::steady_clock;

// 服务器配置
constexpr size_t WORKER_COUNT = 4;
constexpr size_t MAX_PENDING_TASKS = 64;
constexpr size_t MAX_CONNECTIONS = 256;
constexpr size_t MAX_COMMAND_LENGTH = 1024;

constexpr int MAX_EVENTS = 64;
constexpr int COMMAND_TIMEOUT = 15;
constexpr int SEND_TIMEOUT = 15;

// epoll 特殊事件编号
constexpr uint64_t LISTEN_EVENT = 0;
constexpr uint64_t SIGNAL_EVENT = 1;

// 日志互斥锁
mutex log_mutex;

// 自动管理文件描述符
struct FdGuard
{
    int fd;

    explicit FdGuard(int value)
        : fd(value)
    {
    }

    FdGuard(const FdGuard&) = delete;

    FdGuard& operator=(const FdGuard&) = delete;

    ~FdGuard()
    {
        if (fd >= 0)
        {
            close(fd);
        }
    }
};

// 等待接收命令的客户端
struct Connection
{
    int fd;

    string command;

    Clock::time_point deadline;
};

// 客户端连接表
using ConnectionMap =
    unordered_map<uint64_t, Connection>;

// 线程安全日志
void log_message(
    const string& message,
    bool error = false)
{
    lock_guard<mutex> lock(log_mutex);

    ostream& output = error ? cerr : cout;

    output << (error ? "[ERROR]" : "[INFO]")
           << " [Thread "
           << this_thread::get_id()
           << "] "
           << message
           << endl;
}

// 初始化信号处理
int init_signals()
{
    struct sigaction action{};

    action.sa_handler = SIG_IGN;

    sigemptyset(&action.sa_mask);

    if (sigaction(
            SIGPIPE,
            &action,
            nullptr) == -1)
    {
        perror("sigaction");
        return -1;
    }

    // 将退出信号交给 signalfd 处理
    sigset_t mask;

    sigemptyset(&mask);

    sigaddset(&mask, SIGINT);

    sigaddset(&mask, SIGTERM);

    // 在创建工作线程之前屏蔽信号
    if (sigprocmask(
            SIG_BLOCK,
            &mask,
            nullptr) == -1)
    {
        perror("sigprocmask");
        return -1;
    }

    int fd = signalfd(
        -1,
        &mask,
        SFD_NONBLOCK | SFD_CLOEXEC
    );

    if (fd == -1)
    {
        perror("signalfd");
    }

    return fd;
}

// 将文件描述符加入 epoll
bool add_event(
    int epoll_fd,
    int fd,
    uint64_t id,
    uint32_t events)
{
    epoll_event event{};

    event.events = events;

    event.data.u64 = id;

    return epoll_ctl(
        epoll_fd,
        EPOLL_CTL_ADD,
        fd,
        &event
    ) == 0;
}

// 将客户端 Socket 恢复为阻塞模式
bool set_blocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);

    if (flags == -1)
    {
        return false;
    }

    return fcntl(
        fd,
        F_SETFL,
        flags & ~O_NONBLOCK
    ) != -1;
}

// 设置发送超时
bool set_send_timeout(int fd)
{
    timeval timeout{SEND_TIMEOUT, 0};

    return setsockopt(
        fd,
        SOL_SOCKET,
        SO_SNDTIMEO,
        &timeout,
        sizeof(timeout)
    ) == 0;
}

// 发送文件列表
bool handle_list(int client_fd)
{
    string files;

    if (!list_shared_files(files))
    {
        return send_all(
            client_fd,
            "ERR cannot read shared directory\n"
        );
    }

    string header =
        "OK " + to_string(files.size()) + "\n";

    return send_all(client_fd, header) &&
           send_all(client_fd, files);
}

// sendfile 零拷贝传输
bool send_file_content(
    int client_fd,
    int file_fd,
    uint64_t file_size)
{
    off_t offset = 0;

    uint64_t remaining = file_size;

    constexpr size_t CHUNK_SIZE = 1024 * 1024;

    while (remaining > 0)
    {
        size_t count = static_cast<size_t>(
            min<uint64_t>(
                remaining,
                CHUNK_SIZE
            )
        );

        ssize_t sent_bytes = sendfile(
            client_fd,
            file_fd,
            &offset,
            count
        );

        if (sent_bytes < 0 && errno == EINTR)
        {
            continue;
        }

        if (sent_bytes < 0)
        {
            int code = errno;

            log_message(
                "sendfile failed: " +
                string(strerror(code)),
                true
            );

            return false;
        }

        if (sent_bytes == 0)
        {
            log_message(
                "Unexpected end of file.",
                true
            );

            return false;
        }

        remaining -= static_cast<uint64_t>(
            sent_bytes
        );
    }

    return true;
}

// 处理文件下载
bool handle_get(
    int client_fd,
    const string& filename)
{
    uint64_t file_size = 0;

    int file_fd = open_shared_file(
        filename,
        file_size
    );

    if (file_fd == -1)
    {
        return send_all(
            client_fd,
            "ERR file not found or unavailable\n"
        );
    }

    FdGuard file_guard{file_fd};

    log_message(
        "Download request: " + filename +
        ", size: " + to_string(file_size) +
        " bytes"
    );

    string header =
        "OK " + to_string(file_size) + "\n";

    if (!send_all(client_fd, header))
    {
        return false;
    }

    log_message(
        "Transfer method: sendfile"
    );

    bool success = send_file_content(
        client_fd,
        file_fd,
        file_size
    );

    if (success)
    {
        log_message(
            "File sent successfully: " +
            filename
        );
    }

    return success;
}

// 处理已经完整接收的命令
void handle_command(
    int client_fd,
    const string& command)
{
    log_message("Command: " + command);

    bool success;

    if (command == "PING")
    {
        success = send_all(
            client_fd,
            "PONG\n"
        );
    }
    else if (command == "LIST")
    {
        success = handle_list(client_fd);
    }
    else if (command.rfind("GET ", 0) == 0)
    {
        success = handle_get(
            client_fd,
            command.substr(4)
        );
    }
    else
    {
        success = send_all(
            client_fd,
            "ERR unknown command\n"
        );
    }

    if (!success)
    {
        log_message(
            "Request handling failed.",
            true
        );
    }
}

// 工作线程处理客户端
void serve_client(
    int client_fd,
    const string& command)
{
    FdGuard client_guard{client_fd};

    // 工作线程使用阻塞式发送
    if (!set_blocking(client_fd) ||
        !set_send_timeout(client_fd))
    {
        log_message(
            "Cannot configure client socket.",
            true
        );

        return;
    }

    log_message(
        "Worker handling client fd = " +
        to_string(client_fd)
    );

    handle_command(
        client_fd,
        command
    );

    log_message(
        "Client finished, fd = " +
        to_string(client_fd)
    );
}

// 关闭等待中的客户端
void remove_connection(
    int epoll_fd,
    ConnectionMap& connections,
    uint64_t id)
{
    auto it = connections.find(id);

    if (it == connections.end())
    {
        return;
    }

    int fd = it->second.fd;

    epoll_ctl(
        epoll_fd,
        EPOLL_CTL_DEL,
        fd,
        nullptr
    );

    close(fd);

    connections.erase(it);
}

// 将完整请求交给线程池
void dispatch_connection(
    int epoll_fd,
    ConnectionMap& connections,
    uint64_t id,
    ThreadPool& pool)
{
    auto it = connections.find(id);

    if (it == connections.end())
    {
        return;
    }

    int fd = it->second.fd;

    FdGuard guard{fd};

    string command = move(
        it->second.command
    );

    // 移出 epoll，避免主线程和工作线程
    // 同时操作同一个客户端 Socket
    int result = epoll_ctl(
        epoll_fd,
        EPOLL_CTL_DEL,
        fd,
        nullptr
    );

    connections.erase(it);

    if (result == -1)
    {
        log_message(
            "Cannot remove client from epoll.",
            true
        );

        return;
    }

    bool accepted = pool.submit(
        [fd, command = move(command)]()
        {
            serve_client(
                fd,
                command
            );
        }
    );

    if (accepted)
    {
        // 文件描述符所有权移交工作线程
        guard.fd = -1;
    }
    else
    {
        log_message(
            "Thread pool is busy.",
            true
        );

        send_all(
            fd,
            "ERR server busy\n"
        );
    }
}

// 处理新客户端连接
void accept_connections(
    int listen_fd,
    int epoll_fd,
    ConnectionMap& connections,
    uint64_t& next_id)
{
    // 限制每轮接受数量，避免其他事件饥饿
    for (int i = 0; i < 64; ++i)
    {
        int client_fd = accept4(
            listen_fd,
            nullptr,
            nullptr,
            SOCK_NONBLOCK | SOCK_CLOEXEC
        );

        if (client_fd == -1)
        {
            if (errno == EINTR)
            {
                continue;
            }

            if (errno == EAGAIN ||
                errno == EWOULDBLOCK)
            {
                break;
            }

            perror("accept4");

            break;
        }

        FdGuard guard{client_fd};

        if (connections.size() >= MAX_CONNECTIONS)
        {
            send_all(
                client_fd,
                "ERR too many connections\n"
            );

            continue;
        }

        uint64_t id = next_id++;

        if (!add_event(
                epoll_fd,
                client_fd,
                id,
                EPOLLIN | EPOLLRDHUP))
        {
            perror("epoll_ctl ADD client");

            continue;
        }

        connections.emplace(
            id,
            Connection{
                client_fd,
                "",
                Clock::now() +
                chrono::seconds(COMMAND_TIMEOUT)
            }
        );

        // 客户端由连接表负责管理
        guard.fd = -1;

        log_message(
            "Client registered in epoll, fd = " +
            to_string(client_fd)
        );
    }
}

// 非阻塞接收客户端命令
void receive_command(
    int epoll_fd,
    ConnectionMap& connections,
    uint64_t id,
    uint32_t events,
    ThreadPool& pool)
{
    auto it = connections.find(id);

    if (it == connections.end())
    {
        return;
    }

    Connection& client = it->second;

    if (Clock::now() >= client.deadline)
    {
        send_all(
            client.fd,
            "ERR command timeout\n"
        );

        remove_connection(
            epoll_fd,
            connections,
            id
        );

        return;
    }

    char buffer[4096];

    while (true)
    {
        ssize_t n = recv(
            client.fd,
            buffer,
            sizeof(buffer),
            0
        );

        if (n < 0 && errno == EINTR)
        {
            continue;
        }

        // 数据暂时没有准备好
        if (n < 0 &&
            (errno == EAGAIN ||
             errno == EWOULDBLOCK))
        {
            if (events &
                (EPOLLERR |
                 EPOLLHUP |
                 EPOLLRDHUP))
            {
                remove_connection(
                    epoll_fd,
                    connections,
                    id
                );
            }

            return;
        }

        // 客户端断开或接收失败
        if (n <= 0)
        {
            remove_connection(
                epoll_fd,
                connections,
                id
            );

            return;
        }

        // 拼接客户端发送的数据
        for (ssize_t i = 0; i < n; ++i)
        {
            char ch = buffer[i];

            // 一条完整命令接收结束
            if (ch == '\n')
            {
                dispatch_connection(
                    epoll_fd,
                    connections,
                    id,
                    pool
                );

                return;
            }

            if (client.command.size() >=
                MAX_COMMAND_LENGTH)
            {
                send_all(
                    client.fd,
                    "ERR command too long\n"
                );

                remove_connection(
                    epoll_fd,
                    connections,
                    id
                );

                return;
            }

            client.command.push_back(ch);
        }
    }
}

// 清理超过命令接收期限的客户端
void expire_connections(
    int epoll_fd,
    ConnectionMap& connections)
{
    auto now = Clock::now();

    auto it = connections.begin();

    while (it != connections.end())
    {
        if (now >= it->second.deadline)
        {
            int fd = it->second.fd;

            log_message(
                "Command timeout, fd = " +
                to_string(fd)
            );

            send_all(
                fd,
                "ERR command timeout\n"
            );

            epoll_ctl(
                epoll_fd,
                EPOLL_CTL_DEL,
                fd,
                nullptr
            );

            close(fd);

            it = connections.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

// 主程序
int main()
{
    // 初始化信号文件描述符
    int signal_fd = init_signals();

    if (signal_fd == -1)
    {
        return 1;
    }

    FdGuard signal_guard{signal_fd};

    // 创建共享目录
    error_code ec;

    fs::create_directories(
        "shared_files",
        ec
    );

    if (ec)
    {
        cerr << "Cannot create shared directory."
             << endl;

        return 1;
    }

    // 创建非阻塞监听 Socket
    int listen_fd = socket(
        AF_INET,
        SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC,
        0
    );

    if (listen_fd == -1)
    {
        perror("socket");
        return 1;
    }

    FdGuard listen_guard{listen_fd};

    int option = 1;

    if (setsockopt(
            listen_fd,
            SOL_SOCKET,
            SO_REUSEADDR,
            &option,
            sizeof(option)) == -1)
    {
        perror("setsockopt");
        return 1;
    }

    sockaddr_in address{};

    address.sin_family = AF_INET;
    address.sin_port = htons(DEFAULT_PORT);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (bind(
            listen_fd,
            reinterpret_cast<sockaddr*>(&address),
            sizeof(address)) == -1)
    {
        perror("bind");
        return 1;
    }

    if (listen(listen_fd, 128) == -1)
    {
        perror("listen");
        return 1;
    }

    // 创建 epoll 实例
    int epoll_fd = epoll_create1(
        EPOLL_CLOEXEC
    );

    if (epoll_fd == -1)
    {
        perror("epoll_create1");
        return 1;
    }

    FdGuard epoll_guard{epoll_fd};

    // 注册监听 Socket
    if (!add_event(
            epoll_fd,
            listen_fd,
            LISTEN_EVENT,
            EPOLLIN))
    {
        perror("epoll_ctl ADD listen");
        return 1;
    }

    // 注册信号文件描述符
    if (!add_event(
            epoll_fd,
            signal_fd,
            SIGNAL_EVENT,
            EPOLLIN))
    {
        perror("epoll_ctl ADD signal");
        return 1;
    }

    // 初始化线程池
    ThreadPool pool(
        WORKER_COUNT,
        MAX_PENDING_TASKS
    );

    // 保存等待接收命令的客户端
    ConnectionMap connections;

    // 0 和 1 已保留给特殊事件
    uint64_t next_id = 2;

    epoll_event events[MAX_EVENTS];

    cout << "================================"
         << endl;

    cout << "       UnixShare Server"
         << endl;

    cout << "================================"
         << endl;

    cout << "Listening on: 127.0.0.1:"
         << DEFAULT_PORT << endl;

    cout << "I/O mode: epoll (LT)"
         << endl;

    cout << "Worker threads: "
         << WORKER_COUNT << endl;

    cout << "Maximum pending connections: "
         << MAX_CONNECTIONS << endl;

    cout << "Command timeout: "
         << COMMAND_TIMEOUT << "s" << endl;

    cout << "Transfer method: sendfile"
         << endl;

    cout << "================================"
         << endl;

    bool running = true;

    // epoll 主事件循环
    while (running)
    {
        int count = epoll_wait(
            epoll_fd,
            events,
            MAX_EVENTS,
            1000
        );

        if (count == -1)
        {
            if (errno == EINTR)
            {
                continue;
            }

            perror("epoll_wait");

            break;
        }

        for (int i = 0; i < count; ++i)
        {
            uint64_t id = events[i].data.u64;

            if (id == LISTEN_EVENT)
            {
                accept_connections(
                    listen_fd,
                    epoll_fd,
                    connections,
                    next_id
                );
            }
            else if (id == SIGNAL_EVENT)
            {
                signalfd_siginfo info{};

                ssize_t n = read(
                    signal_fd,
                    &info,
                    sizeof(info)
                );

                if (n == sizeof(info))
                {
                    log_message(
                        "Shutdown requested."
                    );

                    running = false;

                    break;
                }
            }
            else
            {
                receive_command(
                    epoll_fd,
                    connections,
                    id,
                    events[i].events,
                    pool
                );
            }
        }

        if (running)
        {
            expire_connections(
                epoll_fd,
                connections
            );
        }
    }

    // 关闭尚未提交给线程池的客户端
    for (auto& entry : connections)
    {
        close(entry.second.fd);
    }

    connections.clear();

    // 停止接受新连接
    close(listen_fd);

    listen_guard.fd = -1;

    log_message(
        "Waiting for worker threads to finish."
    );

    // ThreadPool 析构函数负责等待任务完成
    return 0;
}