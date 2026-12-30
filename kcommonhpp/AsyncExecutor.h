// ConsoleApplication1.cpp : 此文件包含 "main" 函数。程序执行将在此处开始并结束。
//

#pragma once
#include <type_traits>
#include <iostream>
#include <vector>
#include <thread>
#include <future>
#include <functional>
#include <mutex>

// AsyncExecutor: 异步执行多个函数，支持等待所有函数完成或不等待（fire-and-forget）
class AsyncExecutor
{
public:
    // 提交一个函数异步执行，返回 future 供调用者选择是否等待
    template<typename Func, typename... Args>
    auto submit(Func&& func, Args&&... args)
        -> std::future<std::invoke_result_t<Func, Args...>>
    {
        using ReturnType = std::invoke_result_t<Func, Args...>;

        auto task = std::make_shared<std::packaged_task<ReturnType()>>(
            std::bind(std::forward<Func>(func), std::forward<Args>(args)...)
        );

        std::future<ReturnType> fut = task->get_future();

        {
            std::lock_guard<std::mutex> lock(mutex_);
            futures_.emplace_back(std::async(std::launch::async, [task]() {
                (*task)();
            }));
        }

        return fut;
    }

    // 等待所有已提交的函数完成
    void waitAll()
    {
        std::vector<std::future<void>> futures;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            futures = std::move(futures_);
        }
        for (auto& f : futures)
        {
            if (f.valid())
                f.get();
        }
    }

    // 不等待，让所有任务在后台继续运行（析构时自动 detach）
    void detachAll()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        futures_.clear();
    }

private:
    std::mutex mutex_;
    std::vector<std::future<void>> futures_;
};

