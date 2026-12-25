#include <iostream>
#include <cstdio>
#include <new>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/wait.h>

using namespace std;

struct SharedData
{
    int number;
};

int main()
{
    // 创建共享内存
    int shmid = shmget(
        IPC_PRIVATE,
        sizeof(SharedData),
        IPC_CREAT | 0600
    );

    if (shmid == -1)
    {
        perror("shmget");
        return 1;
    }

    // 将共享内存映射到当前进程
    void* address = shmat(shmid, nullptr, 0);

    if (address == reinterpret_cast<void*>(-1))
    {
        perror("shmat");
        shmctl(shmid, IPC_RMID, nullptr);
        return 1;
    }

    SharedData* data = new (address) SharedData{100};

    cout << "Before fork: " << data->number << endl;

    pid_t pid = fork();

    if (pid == -1)
    {
        perror("fork");
        shmdt(address);
        shmctl(shmid, IPC_RMID, nullptr);
        return 1;
    }

    if (pid == 0)
    {
        data->number = 999;

        cout << "Child modified number: "
             << data->number << endl;

        shmdt(address);
        _exit(0);
    }

    // 等待子进程先完成修改
    if (waitpid(pid, nullptr, 0) == -1)
    {
        perror("waitpid");
        shmdt(address);
        shmctl(shmid, IPC_RMID, nullptr);
        return 1;
    }

    cout << "Parent reads number: "
         << data->number << endl;

    // 解除映射
    shmdt(address);

    // 标记删除共享内存
    shmctl(shmid, IPC_RMID, nullptr);

    return 0;
}