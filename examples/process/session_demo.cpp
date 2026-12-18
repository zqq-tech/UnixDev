#include <iostream>
#include <cstdio>
#include <cerrno>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

using namespace std;

void print_process_info(const char* name)
{
    cout << name << endl;

    cout << "PID: " << getpid() << endl;
    cout << "PPID: " << getppid() << endl;
    cout << "PGID: " << getpgrp() << endl;
    cout << "SID: " << getsid(0) << endl;
}

int main()
{
    print_process_info("Parent:");

    pid_t pid = fork();

    if (pid == -1)
    {
        perror("fork");
        return 1;
    }

    if (pid == 0)
    {
        cout << "\nBefore setsid:\n";

        print_process_info("Child:");

        if (setsid() == -1)
        {
            perror("setsid");
            _exit(1);
        }

        cout << "\nAfter setsid:\n";

        print_process_info("Child:");

        _exit(0);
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

    return WIFEXITED(status)
        ? WEXITSTATUS(status)
        : 1;
}