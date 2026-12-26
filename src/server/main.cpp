#include <iostream>
#include <string>
#include <cstdio>
#include <cerrno>

#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include "unixshare/net.hpp"

using namespace std;
using namespace unixshare;

int main()
{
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

        string command;

        if (recv_line(client_fd, command))
        {
            cout << "[INFO] Command: "
                 << command << endl;

            bool sent;

            if (command == "PING")
            {
                sent = send_all(client_fd, "PONG\n");
            }
            else
            {
                sent = send_all(
                    client_fd,
                    "ERR unknown command\n"
                );
            }

            if (!sent)
            {
                cerr << "[ERROR] Send failed." << endl;
            }
        }

        close(client_fd);

        cout << "[INFO] Client disconnected."
             << endl;
    }

    close(listen_fd);

    return 0;
}