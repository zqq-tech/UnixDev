#include <iostream>
#include <string>
#include <cstdio>
#include <cerrno>
#include <cstdint>
#include <charconv>
#include <algorithm>
#include <filesystem>

#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include "unixshare/net.hpp"
#include "unixshare/file_manager.hpp"

using namespace std;
using namespace unixshare;

namespace fs = filesystem;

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
        close(fd);
        return -1;
    }

    return fd;
}

// 解析服务器返回的数据长度
bool parse_size(const string& header, uint64_t& size)
{
    if (header.rfind("OK ", 0) != 0)
    {
        return false;
    }

    const char* begin = header.data() + 3;
    const char* end = header.data() + header.size();

    auto result = from_chars(begin, end, size);

    return result.ec == errc{} &&
           result.ptr == end;
}

// 保证数据全部写入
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

// 接收指定长度的数据，写入目标文件描述符
bool receive_payload(
    int socket_fd,
    int output_fd,
    uint64_t size)
{
    char buffer[65536];

    uint64_t remaining = size;

    while (remaining > 0)
    {
        size_t wanted = static_cast<size_t>(
            min<uint64_t>(remaining, sizeof(buffer))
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
            return false;
        }

        if (!write_all(
                output_fd,
                buffer,
                static_cast<size_t>(n)))
        {
            return false;
        }

        remaining -= static_cast<uint64_t>(n);
    }

    return true;
}

// 获取文件列表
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

    cout << "===== Shared Files =====" << endl;

    if (size == 0)
    {
        cout << "(empty)" << endl;
        return true;
    }

    return receive_payload(
        fd,
        STDOUT_FILENO,
        size
    );
}

// 下载文件
bool request_get(int fd, const string& filename)
{
    if (!valid_filename(filename))
    {
        cerr << "Invalid filename." << endl;
        return false;
    }

    string command = "GET " + filename + "\n";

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
        cerr << header << endl;
        return false;
    }

    error_code ec;

    fs::create_directories("downloads", ec);

    if (ec)
    {
        cerr << "Cannot create downloads directory."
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
        perror("open download file");
        return false;
    }

    cout << "Downloading: " << filename << endl;
    cout << "File size: " << size << " bytes" << endl;

    bool success = receive_payload(
        fd,
        file_fd,
        size
    );

    if (close(file_fd) == -1)
    {
        success = false;
    }

    if (!success)
    {
        unlink(path.c_str());

        cerr << "Download failed. Incomplete file removed."
             << endl;

        return false;
    }

    cout << "Download completed." << endl;
    cout << "Saved to: " << path << endl;

    return true;
}

int main(int argc, char* argv[])
{
    string command = argc >= 2 ? argv[1] : "ping";

    if (!(
        (command == "ping" && argc <= 2) ||
        (command == "list" && argc == 2) ||
        (command == "get" && argc == 3)
    ))
    {
        cerr << "Usage:" << endl;
        cerr << "  " << argv[0] << " ping" << endl;
        cerr << "  " << argv[0] << " list" << endl;
        cerr << "  " << argv[0] << " get <filename>"
             << endl;

        return 1;
    }

    int fd = connect_server();

    if (fd == -1)
    {
        return 1;
    }

    bool success = false;

    if (command == "ping")
    {
        string response;

        success = send_all(fd, "PING\n") &&
                  recv_line(fd, response) &&
                  response == "PONG";

        if (success)
        {
            cout << "Connection successful: "
                 << response << endl;
        }
    }
    else if (command == "list")
    {
        success = request_list(fd);
    }
    else if (command == "get")
    {
        success = request_get(fd, argv[2]);
    }

    close(fd);

    if (!success)
    {
        cerr << "Request failed." << endl;
    }

    return success ? 0 : 1;
}