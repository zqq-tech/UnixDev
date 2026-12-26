#include <iostream>
#include <string>
#include <cstdio>
#include <cerrno>
#include <cstdint>
#include <charconv>
#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <chrono>
#include <thread>

#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>

#include "unixshare/net.hpp"
#include "unixshare/file_manager.hpp"

using namespace std;
using namespace unixshare;

namespace fs = filesystem;

using Clock = chrono::steady_clock;

constexpr int SOCKET_TIMEOUT = 30;

// 演示模式：最大接收速度约 4 MiB/s
constexpr double DEMO_RATE = 4.0 * 1024 * 1024;

// 自动关闭 Socket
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

// 将字节数转换为易读格式
string format_bytes(uint64_t bytes)
{
    const char* units[] = {
        "B", "KiB", "MiB", "GiB", "TiB"
    };

    double value = static_cast<double>(bytes);

    int unit = 0;

    while (value >= 1024.0 && unit < 4)
    {
        value /= 1024.0;

        ++unit;
    }

    ostringstream output;

    output << fixed
           << setprecision(unit == 0 ? 0 : 2)
           << value
           << " "
           << units[unit];

    return output.str();
}

// 显示下载进度条
void show_progress(
    uint64_t received,
    uint64_t total,
    Clock::time_point started)
{
    constexpr int BAR_WIDTH = 30;

    double ratio = total == 0
        ? 1.0
        : static_cast<double>(received) / total;

    ratio = min(ratio, 1.0);

    int filled = static_cast<int>(
        ratio * BAR_WIDTH
    );

    double elapsed = chrono::duration<double>(
        Clock::now() - started
    ).count();

    double speed = elapsed > 0
        ? received / elapsed / (1024.0 * 1024.0)
        : 0.0;

    ostringstream output;

    output << "\r["
           << string(filled, '=')
           << string(BAR_WIDTH - filled, ' ')
           << "] "
           << setw(3)
           << static_cast<int>(ratio * 100)
           << "%  "
           << format_bytes(received)
           << " / "
           << format_bytes(total)
           << "  "
           << fixed
           << setprecision(2)
           << speed
           << " MiB/s"
           << "  "
           << elapsed
           << "s     ";

    cout << output.str() << flush;
}

// 连接服务器
int connect_server()
{
    int fd = socket(
        AF_INET,
        SOCK_STREAM,
        0
    );

    if (fd == -1)
    {
        perror("socket");
        return -1;
    }

    timeval timeout{SOCKET_TIMEOUT, 0};

    if (setsockopt(
            fd,
            SOL_SOCKET,
            SO_RCVTIMEO,
            &timeout,
            sizeof(timeout)) == -1 ||
        setsockopt(
            fd,
            SOL_SOCKET,
            SO_SNDTIMEO,
            &timeout,
            sizeof(timeout)) == -1)
    {
        perror("setsockopt");
        close(fd);
        return -1;
    }

    sockaddr_in address{};

    address.sin_family = AF_INET;
    address.sin_port = htons(DEFAULT_PORT);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (connect(
            fd,
            reinterpret_cast<sockaddr*>(&address),
            sizeof(address)) == -1)
    {
        perror("connect");

        cerr << "连接服务器失败，请检查服务器是否启动。"
             << endl;

        close(fd);

        return -1;
    }

    return fd;
}

// 解析服务器返回的数据长度
bool parse_size(
    const string& header,
    uint64_t& size)
{
    if (header.rfind("OK ", 0) != 0)
    {
        return false;
    }

    const char* begin = header.data() + 3;

    const char* end =
        header.data() + header.size();

    auto result = from_chars(
        begin,
        end,
        size
    );

    return result.ec == errc{} &&
           result.ptr == end;
}

// 完整写入数据
bool write_all(
    int fd,
    const char* data,
    size_t length)
{
    size_t total = 0;

    while (total < length)
    {
        ssize_t n = write(
            fd,
            data + total,
            length - total
        );

        if (n < 0 && errno == EINTR)
        {
            continue;
        }

        if (n <= 0)
        {
            return false;
        }

        total += static_cast<size_t>(n);
    }

    return true;
}

// 接收指定长度的数据
bool receive_payload(
    int socket_fd,
    int output_fd,
    uint64_t size,
    bool display_progress = false,
    bool demo_mode = false)
{
    char buffer[65536];

    uint64_t received = 0;

    auto started = Clock::now();

    auto last_update = started;

    if (display_progress && size > 0)
    {
        show_progress(
            0,
            size,
            started
        );
    }

    while (received < size)
    {
        uint64_t remaining =
            size - received;

        size_t wanted = static_cast<size_t>(
            min<uint64_t>(
                remaining,
                sizeof(buffer)
            )
        );

        ssize_t n = recv(
            socket_fd,
            buffer,
            wanted,
            0
        );

        if (n < 0 && errno == EINTR)
        {
            continue;
        }

        if (n <= 0)
        {
            if (display_progress)
            {
                cout << endl;
            }

            return false;
        }

        if (!write_all(
                output_fd,
                buffer,
                static_cast<size_t>(n)))
        {
            if (display_progress)
            {
                cout << endl;
            }

            return false;
        }

        received += static_cast<uint64_t>(n);

        // 演示限速：控制累计接收速度
        if (demo_mode)
        {
            double expected_seconds =
                received / DEMO_RATE;

            auto expected_time =
                started +
                chrono::duration_cast<Clock::duration>(
                    chrono::duration<double>(
                        expected_seconds
                    )
                );

            this_thread::sleep_until(
                expected_time
            );
        }

        auto now = Clock::now();

        // 每隔至少 100ms 刷新一次进度
        if (display_progress &&
            received < size &&
            now - last_update >=
                chrono::milliseconds(100))
        {
            show_progress(
                received,
                size,
                started
            );

            last_update = now;
        }
    }

    if (display_progress)
    {
        show_progress(
            received,
            size,
            started
        );

        cout << endl;
    }

    return true;
}

// 测试服务器连接
bool request_ping(int fd)
{
    if (!send_all(fd, "PING\n"))
    {
        return false;
    }

    string response;

    if (!recv_line(fd, response))
    {
        return false;
    }

    if (response != "PONG")
    {
        cerr << response << endl;

        return false;
    }

    cout << "服务器连接正常："
         << response << endl;

    return true;
}

// 查看共享文件
bool request_list(int fd)
{
    if (!send_all(fd, "LIST\n"))
    {
        return false;
    }

    string header;

    if (!recv_line(fd, header))
    {
        return false;
    }

    uint64_t size = 0;

    if (!parse_size(header, size))
    {
        cerr << header << endl;

        return false;
    }

    cout << endl;

    cout << "========== 共享文件列表 =========="
         << endl;

    if (size == 0)
    {
        cout << "暂无共享文件。" << endl;

        return true;
    }

    bool success = receive_payload(
        fd,
        STDOUT_FILENO,
        size
    );

    cout << "=================================="
         << endl;

    return success;
}

// 下载指定文件
bool request_get(
    int fd,
    const string& filename,
    bool demo_mode)
{
    if (!valid_filename(filename))
    {
        cerr << "文件名不合法。" << endl;

        return false;
    }

    string command =
        "GET " + filename + "\n";

    if (!send_all(fd, command))
    {
        return false;
    }

    string header;

    if (!recv_line(fd, header))
    {
        return false;
    }

    uint64_t size = 0;

    if (!parse_size(header, size))
    {
        cerr << "服务器响应：" << header << endl;

        return false;
    }

    error_code ec;

    fs::create_directories(
        "downloads",
        ec
    );

    if (ec)
    {
        cerr << "无法创建下载目录。"
             << endl;

        return false;
    }

    string path = "downloads/" + filename;

    int file_fd = open(
        path.c_str(),
        O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW,
        0644
    );

    if (file_fd == -1)
    {
        if (errno == EEXIST)
        {
            cerr << "同名文件已存在，取消下载："
                 << path << endl;
        }
        else
        {
            perror("open download file");
        }

        return false;
    }

    cout << endl;

    cout << "正在下载：" << filename << endl;

    cout << "文件大小：" << format_bytes(size)
         << endl;

    if (demo_mode)
    {
        cout << "演示模式：限速约 4 MiB/s"
             << endl;
    }

    bool success = receive_payload(
        fd,
        file_fd,
        size,
        true,
        demo_mode
    );

    if (close(file_fd) == -1)
    {
        success = false;
    }

    if (!success)
    {
        unlink(path.c_str());

        cerr << "下载失败，已清理不完整文件。"
             << endl;

        return false;
    }

    cout << "下载完成！" << endl;

    cout << "保存路径：" << path << endl;

    return true;
}

// 执行一条完整请求
bool execute_request(
    const string& command,
    const string& filename,
    bool demo_mode)
{
    if (command == "get" &&
        !valid_filename(filename))
    {
        cerr << "文件名不合法。" << endl;

        return false;
    }

    int fd = connect_server();

    if (fd == -1)
    {
        return false;
    }

    FdGuard guard{fd};

    if (command == "ping")
    {
        return request_ping(fd);
    }

    if (command == "list")
    {
        return request_list(fd);
    }

    if (command == "get")
    {
        return request_get(
            fd,
            filename,
            demo_mode
        );
    }

    return false;
}

// 显示主菜单
void show_menu(bool demo_mode)
{
    cout << endl;

    cout << "=================================="
         << endl;

    cout << "     UnixShare 文件共享系统"
         << endl;

    cout << "=================================="
         << endl;

    cout << "服务器：127.0.0.1:"
         << DEFAULT_PORT << endl;

    if (demo_mode)
    {
        cout << "当前模式：限速演示"
             << endl;
    }

    cout << "----------------------------------"
         << endl;

    cout << "1. 测试服务器连接" << endl;
    cout << "2. 查看共享文件" << endl;
    cout << "3. 下载指定文件" << endl;
    cout << "0. 退出系统" << endl;

    cout << "----------------------------------"
         << endl;

    cout << "请选择功能：" << flush;
}

// 交互式客户端
int run_menu(bool demo_mode)
{
    while (true)
    {
        show_menu(demo_mode);

        string choice;

        if (!getline(cin, choice))
        {
            break;
        }

        if (choice == "0")
        {
            cout << "感谢使用 UnixShare！"
                 << endl;

            break;
        }

        bool success = false;

        if (choice == "1")
        {
            success = execute_request(
                "ping",
                "",
                demo_mode
            );
        }
        else if (choice == "2")
        {
            success = execute_request(
                "list",
                "",
                demo_mode
            );
        }
        else if (choice == "3")
        {
            cout << "请输入文件名：" << flush;

            string filename;

            if (!getline(cin, filename))
            {
                break;
            }

            success = execute_request(
                "get",
                filename,
                demo_mode
            );
        }
        else
        {
            cout << "无效选项，请重新输入。"
                 << endl;

            continue;
        }

        if (!success)
        {
            cerr << "操作失败。"
                 << endl;
        }
    }

    return 0;
}

// 显示命令行帮助
void show_usage(const char* program)
{
    cout << "Usage:" << endl;

    cout << "  " << program
         << " [--demo]" << endl;

    cout << "  " << program
         << " ping" << endl;

    cout << "  " << program
         << " list" << endl;

    cout << "  " << program
         << " [--demo] get <filename>"
         << endl;
}

// 主函数
int main(int argc, char* argv[])
{
    bool demo_mode = false;

    int first = 1;

    // 判断是否启用限速演示模式
    if (argc > 1 &&
        string(argv[1]) == "--demo")
    {
        demo_mode = true;

        ++first;
    }

    int remaining = argc - first;

    // 没有指定命令时进入交互菜单
    if (remaining == 0)
    {
        return run_menu(demo_mode);
    }

    string command = argv[first];

    bool success = false;

    // 保留原来的命令行使用方式
    if ((command == "ping" ||
         command == "list") &&
        remaining == 1)
    {
        success = execute_request(
            command,
            "",
            demo_mode
        );
    }
    else if (command == "get" &&
             remaining == 2)
    {
        success = execute_request(
            command,
            argv[first + 1],
            demo_mode
        );
    }
    else
    {
        show_usage(argv[0]);

        return 1;
    }

    return success ? 0 : 1;
}