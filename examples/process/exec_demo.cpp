#include <iostream>
#include <cstdio>
#include <cerrno>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

using namespace std;

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        cerr << "Usage: exec_demo <command> [arguments]\n";
        return 1;
    }

    pid_t pid = fork();

    if (pid == -1)
    {
        perror("fork");
        return 1;
    }

    if (pid == 0)
    {
        cout << "Child PID before exec: "
             << getpid() << endl;

        execvp(argv[1], &argv[1]);

        // 只有 execvp 失败时才会执行下面的代码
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
        cout << "Exit code: "
             << WEXITSTATUS(status) << endl;

        return WEXITSTATUS(status);
    }

    if (WIFSIGNALED(status))
    {
        cout << "Terminated by signal: "
             << WTERMSIG(status) << endl;

        return 128 + WTERMSIG(status);
    }

    return 1;
}