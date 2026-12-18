#include <iostream>
#include <vector>
#include <cstdio>
#include <unistd.h>
#include <sys/stat.h>

using namespace std;

bool print_inode(const char* path)
{
    struct stat info{};

    if (lstat(path, &info) == -1)
    {
        perror("lstat");
        return false;
    }

    cout << path
         << " | inode: " << info.st_ino
         << " | links: " << info.st_nlink
         << '\n';

    return true;
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        cerr << "Usage: link_demo <test_directory>\n";
        return 1;
    }

    if (chdir(argv[1]) == -1)
    {
        perror("chdir");
        return 1;
    }

    // 创建硬链接
    if (link("original.txt", "hard.txt") == -1)
    {
        perror("link");
        return 1;
    }

    // 创建符号链接
    if (symlink("original.txt", "soft.txt") == -1)
    {
        perror("symlink");
        return 1;
    }

    cout << "=== Inode information ===\n";

    if (!print_inode("original.txt") ||
        !print_inode("hard.txt") ||
        !print_inode("soft.txt"))
    {
        return 1;
    }

    vector<char> buffer(4096);

    ssize_t n = readlink(
        "soft.txt",
        buffer.data(),
        buffer.size()
    );

    if (n == -1)
    {
        perror("readlink");
        return 1;
    }

    if (static_cast<size_t>(n) == buffer.size())
    {
        cerr << "Link target may be truncated.\n";
        return 1;
    }

    cout << "\nSymbolic link target: "
         << string(buffer.data(), n)
         << '\n';

    return 0;
}