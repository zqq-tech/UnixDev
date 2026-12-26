#pragma once

#include <string>
#include <cstdint>

namespace unixshare
{
    bool valid_filename(const std::string& name);

    bool list_shared_files(std::string& result);

    int open_shared_file(
        const std::string& name,
        std::uint64_t& size
    );
}