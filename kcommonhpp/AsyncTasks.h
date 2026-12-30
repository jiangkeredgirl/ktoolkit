#pragma once
#include <iostream>
#include <future>
#include <vector>
#include <functional>

// 异步执行多个函数并等待所有结果返回
template<typename R>
std::vector<R> RunAsync(std::vector<std::function<R()>> tasks)
{
    std::vector<std::future<R>> futures;
    futures.reserve(tasks.size());

    // 启动所有异步任务
    for (auto& task : tasks)
    {
        futures.emplace_back(std::async(std::launch::async, task));
    }

    // 等待所有任务完成并收集结果
    std::vector<R> results;
    results.reserve(futures.size());
    for (auto& f : futures)
    {
        results.emplace_back(f.get());
    }

    return results;
}
#if 0
// ========== 测试 ==========
int TaskA()
{
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    std::cout << "TaskA 完成\n";
    return 1;
}

int TaskB()
{
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::cout << "TaskB 完成\n";
    return 2;
}

int TaskC()
{
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    std::cout << "TaskC 完成\n";
    return 3;
}

int main()
{
    std::vector<std::function<int()>> tasks = { TaskA, TaskB, TaskC };

    std::cout << "开始异步执行所有任务...\n";
    std::vector<int> results = RunAsync<int>(tasks);

    std::cout << "\n所有任务结果：";
    for (int r : results)
    {
        std::cout << r << " ";
    }
    std::cout << "\n";

    return 0;
}
#endif
