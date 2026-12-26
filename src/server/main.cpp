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

#include <unistd.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/sendfile.h>
#include <netinet/in.h>

#include "unixshare/net.hpp"
#include "unixshare/file_manager.hpp"
#include "unixshare/thread_pool.hpp"

using namespace std;
using namespace unixshare;

namespace fs = filesystem;

// 日志互斥锁
mutex log_mutex;

// 自动管理文件描述符
struct FdGuard
{
    int fd;

    ~FdGuard()
    {
        if (fd >= 0)
        {
            close(fd);
        }
    }
};

// 线程安全的日志输出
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
bool init_signals()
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
        return false;
    }

    return true;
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

// 使用 sendfile 传输文件内容
bool send_file_content(
    int client_fd,
    int file_fd,
    uint64_t file_size)
{
    // 文件传输起始位置
    off_t offset = 0;

    uint64_t remaining = file_size;

    // 单次最多传输 1 MiB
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

        // 被信号中断，重新尝试
        if (sent_bytes < 0 && errno == EINTR)
        {
            continue;
        }

        // 发送失败
        if (sent_bytes < 0)
        {
            int error_code = errno;

            log_message(
                "sendfile failed: " +
                string(strerror(error_code)),
                true
            );

            return false;
        }

        // 提前到达文件末尾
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

// 处理文件下载请求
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

    // 自动关闭文件描述符
    FdGuard file_guard{file_fd};

    log_message(
        "Download request: " + filename +
        ", size: " + to_string(file_size) +
        " bytes"
    );

    // 先发送文件长度
    string header =
        "OK " + to_string(file_size) + "\n";

    if (!send_all(client_fd, header))
    {
        return false;
    }

    log_message(
        "Transfer method: sendfile (zero-copy)"
    );

    // 零拷贝文件传输
    bool success = send_file_content(
        client_fd,
        file_fd,
        file_size
    );

    if (success)
    {
        log_message(
            "File sent successfully: " +
            filename +
            ", transferred: " +
            to_string(file_size) +
            " bytes"
        );
    }

    return success;
}

// 识别并处理客户端命令
void handle_client(int client_fd)
{
    string command;

    if (!recv_line(client_fd, command))
    {
        return;
    }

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
        string filename = command.substr(4);

        success = handle_get(
            client_fd,
            filename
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

// 工作线程执行的客户端任务
void serve_client(int client_fd)
{
    FdGuard client_guard{client_fd};

    log_message(
        "Client connected, fd = " +
        to_string(client_fd)
    );

    handle_client(client_fd);

    log_message(
        "Client finished, fd = " +
        to_string(client_fd)
    );
}

// 主程序
int main()
{
    // 忽略 SIGPIPE，防止客户端断开导致服务器退出
    if (!init_signals())
    {
        return 1;
    }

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

    // 创建监听 Socket
    int listen_fd = socket(
        AF_INET,
        SOCK_STREAM,
        0
    );

    if (listen_fd == -1)
    {
        perror("socket");
        return 1;
    }

    FdGuard listen_guard{listen_fd};

    // 设置地址复用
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

    // 配置服务器地址
    sockaddr_in address{};

    address.sin_family = AF_INET;
    address.sin_port = htons(DEFAULT_PORT);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    // 绑定地址
    if (bind(
            listen_fd,
            reinterpret_cast<sockaddr*>(&address),
            sizeof(address)) == -1)
    {
        perror("bind");
        return 1;
    }

    // 开始监听
    if (listen(listen_fd, 128) == -1)
    {
        perror("listen");
        return 1;
    }

    // 初始化线程池
    constexpr size_t WORKER_COUNT = 4;
    constexpr size_t MAX_PENDING = 64;

    ThreadPool pool(
        WORKER_COUNT,
        MAX_PENDING
    );

    cout << "================================"
         << endl;

    cout << "       UnixShare Server"
         << endl;

    cout << "================================"
         << endl;

    cout << "Listening on: 127.0.0.1:"
         << DEFAULT_PORT << endl;

    cout << "Shared directory: shared_files/"
         << endl;

    cout << "Worker threads: "
         << WORKER_COUNT << endl;

    cout << "Maximum pending tasks: "
         << MAX_PENDING << endl;

    cout << "Socket operation timeout: 15s"
         << endl;

    cout << "Transfer method: sendfile"
         << endl;

    cout << "================================"
         << endl;

    // 主线程持续接受客户端连接
    while (true)
    {
        int client_fd = accept(
            listen_fd,
            nullptr,
            nullptr
        );

        if (client_fd == -1)
        {
            if (errno == EINTR)
            {
                continue;
            }

            perror("accept");
            break;
        }

        // 设置 Socket 收发超时
        timeval timeout{15, 0};

        if (setsockopt(
                client_fd,
                SOL_SOCKET,
                SO_RCVTIMEO,
                &timeout,
                sizeof(timeout)) == -1 ||
            setsockopt(
                client_fd,
                SOL_SOCKET,
                SO_SNDTIMEO,
                &timeout,
                sizeof(timeout)) == -1)
        {
            log_message(
                "Cannot set socket timeout.",
                true
            );

            close(client_fd);

            continue;
        }

        // 将客户端任务交给线程池
        bool accepted = pool.submit(
            [client_fd]()
            {
                serve_client(client_fd);
            }
        );

        if (!accepted)
        {
            log_message(
                "Task queue is full.",
                true
            );

            send_all(
                client_fd,
                "ERR server busy\n"
            );

            close(client_fd);
        }
    }

    return 0;
}