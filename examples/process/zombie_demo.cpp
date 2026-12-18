#include <iostream>
#include <cstdio>
#include <cerrno>
#include <csignal>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

using namespace std;

int main()
{
    pid_t pid = fork();

    if (pid == -1)
    {
        perror("fork");
        return 1;
    }

    if (pid == 0)
    {
        _exit(0);
    }

    siginfo_t info{};
    int result;

    // 等待子进程终止，但暂时不回收
    do {
        result = waitid(
            P_PID,
            pid,
            &info,
            WEXITED | WNOWAIT
        );
    } while (result == -1 && errno == EINTR);

    if (result == -1)
    {
        perror("waitid");
        return 1;
    }

    cout << "Parent PID: " << getpid() << endl;
    cout << "Zombie PID: " << pid << endl;

    cout << "Observe the zombie within 12 seconds."
         << endl;

    sleep(12);

    int status;
    pid_t waited;

    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);

    if (waited == -1)
    {
        perror("waitpid");
        return 1;
    }

    cout << "Child process reaped." << endl;

    return 0;
}