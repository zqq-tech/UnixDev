#pragma once

#include <string>
#include <string_view>

namespace unixshare
{
    inline constexpr int DEFAULT_PORT = 19090;

    bool send_all(int fd, std::string_view data);

    bool recv_line(int fd, std::string& line);
}