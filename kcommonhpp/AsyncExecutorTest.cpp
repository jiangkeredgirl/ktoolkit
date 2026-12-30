// ConsoleApplication1.cpp : 此文件包含 "main" 函数。程序执行将在此处开始并结束。
//

#include <iostream>
#include <vector>
#include <thread>
#include <future>
#include <functional>
#include <mutex>
#include "AsyncExecutor.h"

// 示例函数
int add(int a, int b)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::cout << "[add] " << a << " + " << b << " = " << (a + b) << "\n";
    return a + b;
}

void printMessage(const std::string& msg)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    std::cout << "[printMessage] " << msg << "\n";
}

int main()
{
    AsyncExecutor executor;

    std::cout << "=== 示例1: 提交多个任务并等待所有完成 ===\n";
    {
        AsyncExecutor ex;

        // 提交任务，可以通过 future 获取返回值
        auto f1 = ex.submit(add, 1, 2);
        auto f2 = ex.submit(add, 3, 4);
        auto f3 = ex.submit(printMessage, std::string("Hello Async!"));

        // 等待所有任务完成
        ex.waitAll();

        std::cout << "f1 result = " << f1.get() << "\n";
        std::cout << "f2 result = " << f2.get() << "\n";
        std::cout << "所有任务已完成\n";
    }

    std::cout << "\n=== 示例2: 提交任务后不等待（fire-and-forget）===\n";
    {
        AsyncExecutor ex;

        ex.submit(printMessage, std::string("Fire and forget 1"));
        ex.submit(printMessage, std::string("Fire and forget 2"));

        // 不等待，主线程继续执行
        ex.detachAll();
        std::cout << "主线程继续执行，不等待后台任务\n";

        // 稍作等待以便观察输出（实际使用中无需此步骤）
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }

    return 0;
}

// 运行程序: Ctrl + F5 或调试 >“开始执行(不调试)”菜单
// 调试程序: F5 或调试 >“开始调试”菜单

// 入门使用技巧: 
//   1. 使用解决方案资源管理器窗口添加/管理文件
//   2. 使用团队资源管理器窗口连接到源代码管理
//   3. 使用输出窗口查看生成输出和其他消息
//   4. 使用错误列表窗口查看错误
//   5. 转到“项目”>“添加新项”以创建新的代码文件，或转到“项目”>“添加现有项”以将现有代码文件添加到项目
//   6. 将来，若要再次打开此项目，请转到“文件”>“打开”>“项目”并选择 .sln 文件
