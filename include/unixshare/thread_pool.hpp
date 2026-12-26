#pragma once

#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <cstddef>

namespace unixshare
{
    class ThreadPool
    {
    public:
        explicit ThreadPool(
            std::size_t worker_count,
            std::size_t max_pending = 64
        );

        ~ThreadPool();

        bool submit(std::function<void()> task);

        // 禁止复制线程池
        ThreadPool(const ThreadPool&) = delete;

        ThreadPool& operator=(const ThreadPool&) = delete;

    private:
        void worker_loop();

        void stop_and_join();

        std::vector<std::thread> workers_;

        std::queue<std::function<void()>> tasks_;

        std::mutex mutex_;

        std::condition_variable condition_;

        bool stopping_ = false;

        const std::size_t max_pending_;
    };
}