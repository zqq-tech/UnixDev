#include <iostream>
#include <string>
#include <cstdio>
#include <cerrno>
#include <algorithm>
#include <filesystem>
#include <cstdint>

#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include "unixshare/net.hpp"
#include "unixshare/file_manager.hpp"

using namespace std;
using namespace unixshare;

namespace fs = filesystem;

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

// 处理文件下载请求
bool handle_get(int client_fd, const string& filename)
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

    cout << "[INFO] Download request: "
         << filename
         << ", size: "
         << file_size
         << " bytes" << endl;

    string header =
        "OK " + to_string(file_size) + "\n";

    if (!send_all(client_fd, header))
    {
        close(file_fd);
        return false;
    }

    char buffer[65536];

    uint64_t remaining = file_size;

    bool success = true;

    while (remaining > 0)
    {
        size_t wanted = static_cast<size_t>(
            min<uint64_t>(remaining, sizeof(buffer))
        );

        ssize_t n = read(
            file_fd,
            buffer,
            wanted
        );

        if (n < 0 && errno == EINTR)
        {
            continue;
        }

        if (n <= 0)
        {
            success = false;
            break;
        }

        if (!send_all(
                client_fd,
                string_view(
                    buffer,
                    static_cast<size_t>(n)
                )))
        {
            success = false;
            break;
        }

        remaining -= static_cast<uint64_t>(n);
    }

    close(file_fd);

    if (success)
    {
        cout << "[INFO] File sent successfully: "
             << filename << endl;
    }

    return success;
}

// 处理一个客户端的请求
void handle_client(int client_fd)
{
    string command;

    if (!recv_line(client_fd, command))
    {
        return;
    }

    cout << "[INFO] Command: "
         << command << endl;

    bool success;

    if (command == "PING")
    {
        success = send_all(client_fd, "PONG\n");
    }
    else if (command == "LIST")
    {
        success = handle_list(client_fd);
    }
    else if (command.rfind("GET ", 0) == 0)
    {
        string filename = command.substr(4);

        success = handle_get(client_fd, filename);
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
        cerr << "[ERROR] Request handling failed."
             << endl;
    }
}

int main()
{
    error_code ec;

    fs::create_directories("shared_files", ec);

    if (ec)
    {
        cerr << "Cannot create shared directory."
             << endl;
        return 1;
    }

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

    int option = 1;

    if (setsockopt(
            listen_fd,
            SOL_SOCKET,
            SO_REUSEADDR,
            &option,
            sizeof(option)) == -1)
    {
        perror("setsockopt");
        close(listen_fd);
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
        close(listen_fd);
        return 1;
    }

    if (listen(listen_fd, 128) == -1)
    {
        perror("listen");
        close(listen_fd);
        return 1;
    }

    cout << "============================" << endl;
    cout << "UnixShare Server" << endl;
    cout << "Listening on 127.0.0.1:"
         << DEFAULT_PORT << endl;
    cout << "Shared directory: shared_files/"
         << endl;
    cout << "============================" << endl;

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

        cout << "[INFO] Client connected: "
             << client_fd << endl;

        handle_client(client_fd);

        close(client_fd);

        cout << "[INFO] Client disconnected."
             << endl;
    }

    close(listen_fd);

    return 0;
}