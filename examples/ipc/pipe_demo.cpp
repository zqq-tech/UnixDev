#include <iostream>
#include <cstdio>
#include <unistd.h>
#include <sys/wait.h>

using namespace std;

int main()
{
    int pipefd[2];

    if (pipe(pipefd) == -1)
    {
        perror("pipe");
        return 1;
    }

    pid_t producer = fork();

    if (producer == -1)
    {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return 1;
    }

    if (producer == 0)
    {
        // 生产者不需要读取管道
        close(pipefd[0]);

        // 将标准输出重定向到管道写端
        if (dup2(pipefd[1], STDOUT_FILENO) == -1)
        {
            perror("dup2");
            _exit(1);
        }

        close(pipefd[1]);

        execlp("ls", "ls", "-1", "examples", nullptr);

        perror("execlp ls");
        _exit(1);
    }

    pid_t consumer = fork();

    if (consumer == -1)
    {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        waitpid(producer, nullptr, 0);
        return 1;
    }

    if (consumer == 0)
    {
        // 消费者不需要写入管道
        close(pipefd[1]);

        // 将标准输入重定向到管道读端
        if (dup2(pipefd[0], STDIN_FILENO) == -1)
        {
            perror("dup2");
            _exit(1);
        }

        close(pipefd[0]);

        execlp("wc", "wc", "-l", nullptr);

        perror("execlp wc");
        _exit(1);
    }

    // 父进程不参与数据传输
    close(pipefd[0]);
    close(pipefd[1]);

    waitpid(producer, nullptr, 0);
    waitpid(consumer, nullptr, 0);

    cout << "Pipeline finished." << endl;

    return 0;
}