#include <iostream>
#include <queue>
#include <cstring>
#include <cstdlib>
#include <pthread.h>
#include <unistd.h>

using namespace std;

constexpr size_t CAPACITY = 3;
constexpr int TASK_COUNT = 10;

queue<int> task_queue;

bool production_done = false;

pthread_mutex_t queue_mutex =
    PTHREAD_MUTEX_INITIALIZER;

pthread_cond_t not_empty =
    PTHREAD_COND_INITIALIZER;

pthread_cond_t not_full =
    PTHREAD_COND_INITIALIZER;

void check(int rc, const char* operation)
{
    if (rc != 0)
    {
        cerr << operation << ": "
             << strerror(rc) << endl;

        abort();
    }
}

// 生产者
void* producer(void* arg)
{
    (void)arg;

    for (int i = 1; i <= TASK_COUNT; ++i)
    {
        check(
            pthread_mutex_lock(&queue_mutex),
            "lock"
        );

        // 队列满时等待
        while (task_queue.size() >= CAPACITY)
        {
            check(
                pthread_cond_wait(
                    &not_full,
                    &queue_mutex
                ),
                "cond_wait"
            );
        }

        task_queue.push(i);

        cout << "Produced: " << i << endl;

        check(
            pthread_cond_signal(&not_empty),
            "cond_signal"
        );

        check(
            pthread_mutex_unlock(&queue_mutex),
            "unlock"
        );
    }

    check(
        pthread_mutex_lock(&queue_mutex),
        "lock"
    );

    production_done = true;

    // 通知所有可能正在等待的消费者
    check(
        pthread_cond_broadcast(&not_empty),
        "cond_broadcast"
    );

    check(
        pthread_mutex_unlock(&queue_mutex),
        "unlock"
    );

    return nullptr;
}

// 消费者
void* consumer(void* arg)
{
    (void)arg;

    while (true)
    {
        check(
            pthread_mutex_lock(&queue_mutex),
            "lock"
        );

        // 没有任务且生产尚未结束时等待
        while (task_queue.empty() && !production_done)
        {
            check(
                pthread_cond_wait(
                    &not_empty,
                    &queue_mutex
                ),
                "cond_wait"
            );
        }

        // 生产结束且没有剩余任务
        if (task_queue.empty() && production_done)
        {
            check(
                pthread_mutex_unlock(&queue_mutex),
                "unlock"
            );

            break;
        }

        int task = task_queue.front();

        task_queue.pop();

        cout << "Consumed: " << task << endl;

        check(
            pthread_cond_signal(&not_full),
            "cond_signal"
        );

        check(
            pthread_mutex_unlock(&queue_mutex),
            "unlock"
        );
    }

    return nullptr;
}

int main()
{
    pthread_t producer_thread;
    pthread_t consumer_thread;

    check(
        pthread_create(
            &producer_thread,
            nullptr,
            producer,
            nullptr
        ),
        "pthread_create producer"
    );

    check(
        pthread_create(
            &consumer_thread,
            nullptr,
            consumer,
            nullptr
        ),
        "pthread_create consumer"
    );

    check(
        pthread_join(producer_thread, nullptr),
        "join producer"
    );

    check(
        pthread_join(consumer_thread, nullptr),
        "join consumer"
    );

    check(
        pthread_cond_destroy(&not_empty),
        "destroy not_empty"
    );

    check(
        pthread_cond_destroy(&not_full),
        "destroy not_full"
    );

    check(
        pthread_mutex_destroy(&queue_mutex),
        "destroy mutex"
    );

    cout << "All tasks completed.\n";

    return 0;
}