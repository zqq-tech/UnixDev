#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <vector>
#include <functional>
#include <chrono>
#include <atomic>
#include <stdexcept>
#include <exception>
#include <utility>

using namespace std;

class ThreadPool
{
private:
    vector<thread> workers;

    queue<function<void()>> tasks;

    mutex queue_mutex;

    condition_variable condition;

    bool stopping = false;

    // 工作线程循环
    void worker_loop()
    {
        while (true)
        {
            function<void()> task;

            {
                unique_lock<mutex> lock(queue_mutex);

                // 等待任务或关闭通知
                condition.wait(
                    lock,
                    [this]()
                    {
                        return stopping ||
                               !tasks.empty();
                    }
                );

                // 关闭后继续处理已有任务
                if (stopping && tasks.empty())
                    return;

                task = move(tasks.front());

                tasks.pop();
            }

            // 释放队列锁后再执行任务
            try
            {
                task();
            }
            catch (const exception& e)
            {
                cerr << "Task exception: "
                     << e.what() << '\n';
            }
            catch (...)
            {
                cerr << "Unknown task exception.\n";
            }
        }
    }

public:
    // 创建线程池
    explicit ThreadPool(size_t thread_count)
    {
        if (thread_count == 0)
        {
            throw invalid_argument(
                "Thread count must be positive."
            );
        }

        try
        {
            for (size_t i = 0; i < thread_count; ++i)
            {
                workers.emplace_back(
                    [this]()
                    {
                        worker_loop();
                    }
                );
            }
        }
        catch (...)
        {
            shutdown();
            throw;
        }
    }

    // 禁止复制线程池
    ThreadPool(const ThreadPool&) = delete;

    ThreadPool& operator=(const ThreadPool&) = delete;

    // 提交任务
    bool submit(function<void()> task)
    {
        {
            lock_guard<mutex> lock(queue_mutex);

            if (stopping)
                return false;

            tasks.push(move(task));
        }

        condition.notify_one();

        return true;
    }

    // 关闭线程池并等待已有任务完成
    void shutdown()
    {
        {
            lock_guard<mutex> lock(queue_mutex);

            stopping = true;
        }

        condition.notify_all();

        for (thread& worker : workers)
        {
            if (worker.joinable())
            {
                worker.join();
            }
        }
    }

    // 析构时自动回收线程
    ~ThreadPool()
    {
        shutdown();
    }
};

int main()
{
    mutex output_mutex;

    atomic<int> completed{0};

    // 创建包含三个工作线程的线程池
    ThreadPool pool(3);

    // 提交十个任务
    for (int i = 1; i <= 10; ++i)
    {
        bool accepted = pool.submit(
            [i, &output_mutex, &completed]()
            {
                {
                    lock_guard<mutex> lock(output_mutex);

                    cout << "Task " << i
                         << " started by thread "
                         << this_thread::get_id()
                         << endl;
                }

                // 模拟耗时任务
                this_thread::sleep_for(
                    chrono::milliseconds(300)
                );

                ++completed;

                {
                    lock_guard<mutex> lock(output_mutex);

                    cout << "Task " << i
                         << " finished."
                         << endl;
                }
            }
        );

        if (!accepted)
        {
            cerr << "Task submission failed.\n";
            return 1;
        }
    }

    // 等待全部剩余任务执行完毕
    pool.shutdown();

    cout << "\nCompleted tasks: "
         << completed.load() << endl;

    return completed.load() == 10 ? 0 : 1;
}