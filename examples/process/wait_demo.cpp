#include <iostream>
#include <cstdio>
#include <cerrno>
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
        cout << "Child is working..." << endl;

        sleep(3);

        cout << "Child finished." << endl;

        _exit(7);
    }

    int status;

    while (true)
    {
        pid_t result = waitpid(
            pid,
            &status,
            WNOHANG
        );

        if (result == 0)
        {
            cout << "Parent: child is still running."
                 << endl;

            sleep(1);
            continue;
        }

        if (result == -1)
        {
            if (errno == EINTR)
                continue;

            perror("waitpid");
            return 1;
        }

        if (WIFEXITED(status))
        {
            cout << "Child exited normally." << endl;

            cout << "Exit code: "
                 << WEXITSTATUS(status) << endl;
        }
        else if (WIFSIGNALED(status))
        {
            cout << "Child terminated by signal: "
                 << WTERMSIG(status) << endl;
        }

        break;
    }

    return 0;
}