#include <iostream>
#include <string>
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <pthread.h>
#include <fcntl.h>
#include <unistd.h>

using namespace std;

struct WriteTask
{
    int fd;
    off_t offset;
    string data;
    bool success;
};

void* write_segment(void* arg)
{
    WriteTask* task =
        static_cast<WriteTask*>(arg);

    size_t written = 0;

    while (written < task->data.size())
    {
        ssize_t n = pwrite(
            task->fd,
            task->data.data() + written,
            task->data.size() - written,
            task->offset +
                static_cast<off_t>(written)
        );

        if (n == -1)
        {
            if (errno == EINTR)
                continue;

            perror("pwrite");
            task->success = false;
            return nullptr;
        }

        if (n == 0)
        {
            cerr << "Write made no progress.\n";
            task->success = false;
            return nullptr;
        }

        written += static_cast<size_t>(n);
    }

    task->success = true;

    return nullptr;
}

int main()
{
    int fd = open(
        "build/thread/parallel.txt",
        O_WRONLY | O_CREAT | O_TRUNC,
        0644
    );

    if (fd == -1)
    {
        perror("open");
        return 1;
    }

    WriteTask tasks[2] = {
        {fd, 0, "ABCDE\n", false},
        {fd, 6, "12345\n", false}
    };

    pthread_t threads[2];

    int created = 0;

    for (int i = 0; i < 2; ++i)
    {
        int rc = pthread_create(
            &threads[i],
            nullptr,
            write_segment,
            &tasks[i]
        );

        if (rc != 0)
        {
            cerr << "pthread_create: "
                 << strerror(rc) << endl;

            break;
        }

        ++created;
    }

    for (int i = 0; i < created; ++i)
    {
        int rc = pthread_join(threads[i], nullptr);

        if (rc != 0)
        {
            cerr << "pthread_join: "
                 << strerror(rc) << endl;

            return 1;
        }
    }

    bool success =
        created == 2 &&
        tasks[0].success &&
        tasks[1].success;

    if (close(fd) == -1)
    {
        perror("close");
        success = false;
    }

    if (!success)
        return 1;

    cout << "Parallel file writing completed.\n";

    return 0;
}