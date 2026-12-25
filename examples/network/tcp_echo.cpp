#include <iostream>
#include <string>
#include <cstring>
#include <cstdio>
#include <cerrno>

#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

using namespace std;

constexpr int PORT = 19090;

// 确保全部数据发送完成
bool send_all(int fd, const char* data, size_t length)
{
    size_t total = 0;

    while (total < length)
    {
        ssize_t n = send(
            fd,
            data + total,
            length - total,
            MSG_NOSIGNAL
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

// 服务器
int run_server()
{
    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (listen_fd == -1)
    {
        perror("socket");
        return 1;
    }

    sockaddr_in address{};

    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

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

    if (bind(
            listen_fd,
            reinterpret_cast<sockaddr*>(&address),
            sizeof(address)) == -1)
    {
        perror("bind");
        close(listen_fd);
        return 1;
    }

    if (listen(listen_fd, 16) == -1)
    {
        perror("listen");
        close(listen_fd);
        return 1;
    }

    cout << "Server listening on 127.0.0.1:"
         << PORT << endl;

    sockaddr_in client_address{};
    socklen_t client_length = sizeof(client_address);

    int client_fd = accept(
        listen_fd,
        reinterpret_cast<sockaddr*>(&client_address),
        &client_length
    );

    if (client_fd == -1)
    {
        perror("accept");
        close(listen_fd);
        return 1;
    }

    cout << "Client connected." << endl;

    char buffer[4096];
    bool success = true;

    while (true)
    {
        ssize_t n = recv(
            client_fd,
            buffer,
            sizeof(buffer),
            0
        );

        if (n < 0 && errno == EINTR)
        {
            continue;
        }

        if (n < 0)
        {
            perror("recv");
            success = false;
            break;
        }

        if (n == 0)
        {
            cout << "Client finished sending." << endl;
            break;
        }

        cout << "Received: ";
        cout.write(buffer, n);
        cout << endl;

        if (!send_all(client_fd, buffer, n))
        {
            perror("send");
            success = false;
            break;
        }
    }

    close(client_fd);
    close(listen_fd);

    return success ? 0 : 1;
}

// 客户端
int run_client()
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);

    if (fd == -1)
    {
        perror("socket");
        return 1;
    }

    sockaddr_in address{};

    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (connect(
            fd,
            reinterpret_cast<sockaddr*>(&address),
            sizeof(address)) == -1)
    {
        perror("connect");
        close(fd);
        return 1;
    }

    cout << "Connected to server." << endl;

    string message = "Hello, UNIX TCP!";

    if (!send_all(fd, message.data(), message.size()))
    {
        perror("send");
        close(fd);
        return 1;
    }

    cout << "Sent: " << message << endl;

    // 不再发送数据，但仍然可以接收
    if (shutdown(fd, SHUT_WR) == -1)
    {
        perror("shutdown");
        close(fd);
        return 1;
    }

    char buffer[4096];

    cout << "Echo: ";

    while (true)
    {
        ssize_t n = recv(fd, buffer, sizeof(buffer), 0);

        if (n < 0 && errno == EINTR)
        {
            continue;
        }

        if (n < 0)
        {
            perror("recv");
            close(fd);
            return 1;
        }

        if (n == 0)
        {
            break;
        }

        cout.write(buffer, n);
    }

    cout << endl;

    close(fd);

    return 0;
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        cerr << "Usage: " << argv[0]
             << " server|client" << endl;

        return 1;
    }

    string mode = argv[1];

    if (mode == "server")
    {
        return run_server();
    }

    if (mode == "client")
    {
        return run_client();
    }

    cerr << "Invalid mode." << endl;

    return 1;
}