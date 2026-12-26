#include "unixshare/thread_pool.hpp"

#include <iostream>
#include <utility>
#include <stdexcept>
#include <exception>

using namespace std;

namespace unixshare
{
    ThreadPool::ThreadPool(
        size_t worker_count,
        size_t max_pending)
        : max_pending_(max_pending)
    {
        if (worker_count == 0 || max_pending == 0)
        {
            throw invalid_argument(
                "Invalid thread pool configuration"
            );
        }

        try
        {
            for (size_t i = 0; i < worker_count; ++i)
            {
                workers_.emplace_back(
                    [this]()
                    {
                        worker_loop();
                    }
                );
            }
        }
        catch (...)
        {
            stop_and_join();
            throw;
        }
    }

    ThreadPool::~ThreadPool()
    {
        stop_and_join();
    }

    bool ThreadPool::submit(function<void()> task)
    {
        if (!task)
        {
            return false;
        }

        {
            lock_guard<mutex> lock(mutex_);

            if (stopping_ ||
                tasks_.size() >= max_pending_)
            {
                return false;
            }

            tasks_.push(move(task));
        }

        // 唤醒一个等待中的工作线程
        condition_.notify_one();

        return true;
    }

    void ThreadPool::worker_loop()
    {
        while (true)
        {
            function<void()> task;

            {
                unique_lock<mutex> lock(mutex_);

                condition_.wait(
                    lock,
                    [this]()
                    {
                        return stopping_ ||
                               !tasks_.empty();
                    }
                );

                if (stopping_ && tasks_.empty())
                {
                    return;
                }

                task = move(tasks_.front());

                tasks_.pop();
            }

            // 此时已经释放互斥锁
            try
            {
                task();
            }
            catch (const exception& e)
            {
                cerr << "Thread pool task failed: "
                     << e.what() << endl;
            }
            catch (...)
            {
                cerr << "Unknown task error." << endl;
            }
        }
    }

    void ThreadPool::stop_and_join()
    {
        {
            lock_guard<mutex> lock(mutex_);

            stopping_ = true;
        }

        condition_.notify_all();

        for (auto& worker : workers_)
        {
            if (worker.joinable())
            {
                worker.join();
            }
        }
    }
}