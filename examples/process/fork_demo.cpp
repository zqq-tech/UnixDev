#include <iostream>
#include <cstdio>
#include <cerrno>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

using namespace std;

int main()
{
    int value = 100;

    cout << "Before fork, PID = "
         << getpid() << endl;

    pid_t pid = fork();

    if (pid == -1)
    {
        perror("fork");
        return 1;
    }

    if (pid == 0)
    {
        // 子进程
        value += 50;

        cout << "Child process: " << getpid() << endl;
        cout << "Parent PID: " << getppid() << endl;
        cout << "Child value: " << value << endl;

        _exit(0);
    }

    // 父进程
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

    cout << "Parent process: " << getpid() << endl;
    cout << "Child PID: " << pid << endl;
    cout << "Parent value: " << value << endl;

    return 0;
}