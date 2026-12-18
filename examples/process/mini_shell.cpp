#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

using namespace std;

// 将命令字符串拆分为参数
vector<string> parse_command(const string& line)
{
    vector<string> tokens;

    istringstream input(line);

    string token;

    while (input >> token)
    {
        tokens.push_back(token);
    }

    return tokens;
}

// 执行外部命令
int execute_command(vector<string>& tokens)
{
    vector<char*> args;

    for (string& token : tokens)
    {
        args.push_back(token.data());
    }

    // execvp 的参数数组必须以空指针结束
    args.push_back(nullptr);

    pid_t pid = fork();

    if (pid == -1)
    {
        perror("fork");
        return 1;
    }

    if (pid == 0)
    {
        execvp(args[0], args.data());

        int error = errno;

        perror("execvp");

        _exit(error == ENOENT ? 127 : 126);
    }

    int status;
    pid_t result;

    do {
        result = waitpid(pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1)
    {
        perror("waitpid");
        return 1;
    }

    if (WIFEXITED(status))
    {
        return WEXITSTATUS(status);
    }

    if (WIFSIGNALED(status))
    {
        return 128 + WTERMSIG(status);
    }

    return 1;
}

int main()
{
    string line;

    int last_status = 0;

    cout << "UnixDev Mini Shell\n";
    cout << "Type exit to quit.\n";

    while (true)
    {
        // 显示提示符
        if (isatty(STDIN_FILENO))
        {
            cout << "unixdev$ " << flush;
        }

        if (!getline(cin, line))
            break;

        vector<string> tokens = parse_command(line);

        if (tokens.empty())
            continue;

        // 内置命令：exit
        if (tokens[0] == "exit")
        {
            break;
        }

        // 内置命令：cd
        if (tokens[0] == "cd")
        {
            if (tokens.size() > 2)
            {
                cerr << "Usage: cd [directory]\n";
                last_status = 1;
                continue;
            }

            const char* path;

            if (tokens.size() == 1)
                path = getenv("HOME");
            else
                path = tokens[1].c_str();

            if (path == nullptr)
            {
                cerr << "HOME is not set.\n";
                last_status = 1;
                continue;
            }

            if (chdir(path) == -1)
            {
                perror("cd");
                last_status = 1;
            }
            else
            {
                last_status = 0;
            }

            continue;
        }

        // 自行维护的状态查询命令
        if (tokens[0] == "status")
        {
            cout << last_status << '\n';
            continue;
        }

        // 外部命令
        last_status = execute_command(tokens);
    }

    cout << "Goodbye!\n";

    return last_status;
}