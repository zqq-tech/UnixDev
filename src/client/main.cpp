#include <iostream>
#include <string>
#include <cstdio>

#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include "unixshare/net.hpp"

using namespace std;
using namespace unixshare;

int main()
{
    int fd = socket(
        AF_INET,
        SOCK_STREAM,
        0
    );

    if (fd == -1)
    {
        perror("socket");
        return 1;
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
        return 1;
    }

    cout << "============================" << endl;
    cout << "UnixShare Client" << endl;
    cout << "Connected to server." << endl;
    cout << "============================" << endl;

    cout << "Sending PING..." << endl;

    if (!send_all(fd, "PING\n"))
    {
        cerr << "Send failed." << endl;
        close(fd);
        return 1;
    }

    string response;

    if (!recv_line(fd, response))
    {
        cerr << "Receive failed." << endl;
        close(fd);
        return 1;
    }

    cout << "Server response: "
         << response << endl;

    if (response == "PONG")
    {
        cout << "Connection test successful."
             << endl;
    }

    close(fd);

    return response == "PONG" ? 0 : 1;
}