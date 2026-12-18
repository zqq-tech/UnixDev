#include <iostream>
#include <string>
#include <set>
#include <utility>
#include <cstdio>
#include <cerrno>
#include <dirent.h>
#include <sys/stat.h>

using namespace std;

// 使用设备编号和 inode 唯一标识文件
set<pair<dev_t, ino_t>> visited;

bool success = true;

string join_path(
    const string& directory,
    const string& name)
{
    if (!directory.empty() && directory.back() == '/')
        return directory + name;

    return directory + "/" + name;
}

unsigned long long calculate_size(const string& path)
{
    struct stat info{};

    // 不跟随最后一层符号链接
    if (lstat(path.c_str(), &info) == -1)
    {
        perror(path.c_str());
        success = false;
        return 0;
    }

    pair<dev_t, ino_t> file_id = {
        info.st_dev,
        info.st_ino
    };

    // 避免重复统计同一 inode
    if (!visited.insert(file_id).second)
        return 0;

    unsigned long long total =
        static_cast<unsigned long long>(info.st_blocks) * 512;

    // 非目录文件直接返回
    if (!S_ISDIR(info.st_mode))
        return total;

    DIR* dir = opendir(path.c_str());

    if (dir == nullptr)
    {
        perror("opendir");
        success = false;
        return total;
    }

    while (true)
    {
        errno = 0;

        struct dirent* entry = readdir(dir);

        if (entry == nullptr)
        {
            if (errno != 0)
            {
                perror("readdir");
                success = false;
            }

            break;
        }

        string name = entry->d_name;

        // 避免递归进入当前目录和父目录
        if (name == "." || name == "..")
            continue;

        string child_path = join_path(path, name);

        total += calculate_size(child_path);
    }

    if (closedir(dir) == -1)
    {
        perror("closedir");
        success = false;
    }

    return total;
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        cerr << "Usage: mini_du <path>\n";
        return 1;
    }

    unsigned long long size =
        calculate_size(argv[1]);

    cout << "Allocated size: "
         << size << " bytes\n";

    cout << "Allocated size: "
         << size / 1024.0 << " KiB\n";

    return success ? 0 : 1;
}