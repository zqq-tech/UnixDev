#include "unixshare/file_manager.hpp"

#include <filesystem>
#include <vector>
#include <algorithm>
#include <system_error>

#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

using namespace std;

namespace fs = filesystem;

namespace unixshare
{
    bool valid_filename(const string& name)
    {
        if (name.empty() || name.size() > 255)
        {
            return false;
        }

        if (name == "." || name == "..")
        {
            return false;
        }

        for (unsigned char ch : name)
        {
            if (ch == '/' || ch == '\\' ||
                ch < 32 || ch == 127)
            {
                return false;
            }
        }

        return true;
    }

    bool list_shared_files(string& result)
    {
        result.clear();

        vector<string> files;
        error_code ec;

        fs::directory_iterator it("shared_files", ec);
        fs::directory_iterator end;

        while (!ec && it != end)
        {
            error_code status_ec;

            auto status = it->symlink_status(status_ec);

            if (!status_ec && fs::is_regular_file(status))
            {
                string name = it->path().filename().string();

                if (valid_filename(name))
                {
                    files.push_back(name);
                }
            }

            it.increment(ec);
        }

        if (ec)
        {
            return false;
        }

        sort(files.begin(), files.end());

        for (const auto& name : files)
        {
            result += name + "\n";
        }

        return true;
    }

    int open_shared_file(
        const string& name,
        uint64_t& size)
    {
        if (!valid_filename(name))
        {
            return -1;
        }

        int dir_fd = open(
            "shared_files",
            O_RDONLY | O_DIRECTORY | O_NOFOLLOW
        );

        if (dir_fd == -1)
        {
            return -1;
        }

        int fd = openat(
            dir_fd,
            name.c_str(),
            O_RDONLY | O_NOFOLLOW | O_NONBLOCK
        );

        close(dir_fd);

        if (fd == -1)
        {
            return -1;
        }

        struct stat info{};

        if (fstat(fd, &info) == -1 ||
            !S_ISREG(info.st_mode) ||
            info.st_size < 0)
        {
            close(fd);
            return -1;
        }

        size = static_cast<uint64_t>(info.st_size);

        return fd;
    }
}