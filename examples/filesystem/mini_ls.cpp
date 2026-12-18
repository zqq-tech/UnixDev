#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdio>
#include <cerrno>
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <unistd.h>

using namespace std;

// 根据 st_mode 生成文件类型及权限字符串
string get_permissions(mode_t mode)
{
    string result = "----------";

    if (S_ISDIR(mode))
        result[0] = 'd';
    else if (S_ISLNK(mode))
        result[0] = 'l';
    else if (S_ISCHR(mode))
        result[0] = 'c';
    else if (S_ISBLK(mode))
        result[0] = 'b';
    else if (S_ISFIFO(mode))
        result[0] = 'p';
    else if (S_ISSOCK(mode))
        result[0] = 's';
    else if (!S_ISREG(mode))
        result[0] = '?';

    mode_t masks[] = {
        S_IRUSR, S_IWUSR, S_IXUSR,
        S_IRGRP, S_IWGRP, S_IXGRP,
        S_IROTH, S_IWOTH, S_IXOTH
    };

    const char symbols[] = "rwxrwxrwx";

    for (int i = 0; i < 9; ++i)
    {
        if (mode & masks[i])
            result[i + 1] = symbols[i];
    }

    // 特殊权限位
    if (mode & S_ISUID)
        result[3] = (mode & S_IXUSR) ? 's' : 'S';

    if (mode & S_ISGID)
        result[6] = (mode & S_IXGRP) ? 's' : 'S';

    if (mode & S_ISVTX)
        result[9] = (mode & S_IXOTH) ? 't' : 'T';

    return result;
}

// 获取用户名
string get_username(uid_t uid)
{
    struct passwd* user = getpwuid(uid);

    if (user != nullptr)
        return user->pw_name;

    return to_string(uid);
}

// 获取用户组名称
string get_groupname(gid_t gid)
{
    struct group* group_info = getgrgid(gid);

    if (group_info != nullptr)
        return group_info->gr_name;

    return to_string(gid);
}

// 拼接目录与文件名
string join_path(const string& dir, const string& name)
{
    if (!dir.empty() && dir.back() == '/')
        return dir + name;

    return dir + "/" + name;
}

// 输出详细文件属性
bool print_long_format(
    const string& directory,
    const string& name)
{
    string path = join_path(directory, name);

    struct stat info{};

    if (lstat(path.c_str(), &info) == -1)
    {
        perror(path.c_str());
        return false;
    }

    string username = get_username(info.st_uid);
    string groupname = get_groupname(info.st_gid);

    char time_buffer[32] = "unknown";

    struct tm local_time{};

    if (localtime_r(&info.st_mtime, &local_time))
    {
        strftime(
            time_buffer,
            sizeof(time_buffer),
            "%Y-%m-%d %H:%M",
            &local_time
        );
    }

    cout << get_permissions(info.st_mode) << " ";

    cout << setw(3)
         << info.st_nlink << " ";

    cout << left << setw(12)
         << username;

    cout << left << setw(12)
         << groupname;

    cout << right << setw(8)
         << info.st_size << " ";

    cout << time_buffer << " ";

    cout << name;

    // 显示符号链接指向的路径
    if (S_ISLNK(info.st_mode))
    {
        char buffer[4096];

        ssize_t n = readlink(
            path.c_str(),
            buffer,
            sizeof(buffer)
        );

        if (n >= 0)
        {
            cout << " -> " << string(buffer, n);

            if (static_cast<size_t>(n) == sizeof(buffer))
                cout << " [possibly truncated]";
        }
    }

    cout << '\n';

    return true;
}

int main(int argc, char* argv[])
{
    bool show_all = false;
    bool long_format = false;
    bool path_set = false;

    string directory = ".";

    // 解析命令行参数
    for (int i = 1; i < argc; ++i)
    {
        string arg = argv[i];

        if (arg == "-a")
        {
            show_all = true;
        }
        else if (arg == "-l")
        {
            long_format = true;
        }
        else if (arg == "-al" || arg == "-la")
        {
            show_all = true;
            long_format = true;
        }
        else if (!arg.empty() && arg[0] == '-')
        {
            cerr << "Unknown option: " << arg << '\n';
            return 1;
        }
        else if (!path_set)
        {
            directory = arg;
            path_set = true;
        }
        else
        {
            cerr << "Only one directory is supported.\n";
            return 1;
        }
    }

    DIR* dir = opendir(directory.c_str());

    if (dir == nullptr)
    {
        perror("opendir");
        return 1;
    }

    vector<string> files;

    bool success = true;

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

        if (!show_all &&
            !name.empty() &&
            name[0] == '.')
        {
            continue;
        }

        files.push_back(name);
    }

    if (closedir(dir) == -1)
    {
        perror("closedir");
        return 1;
    }

    // 按名称排序
    sort(files.begin(), files.end());

    for (const string& name : files)
    {
        if (long_format)
        {
            if (!print_long_format(directory, name))
                success = false;
        }
        else
        {
            cout << name << '\n';
        }
    }

    return success ? 0 : 1;
}