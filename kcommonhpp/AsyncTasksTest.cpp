#include <iostream>
#include <future>
#include <vector>
#include <functional>
#include <string>
#include <stdexcept>
#include <chrono>
#include <cassert>
#include <thread>

// =====================================================================
// 被测函数：RunAsync
// =====================================================================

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

// =====================================================================
// 单元测试工具宏
// =====================================================================

#define TEST_CASE(name) \
    void name(); \
    struct _Register_##name { _Register_##name() { testRegistry().push_back({#name, name}); } } _reg_##name; \
    void name()

struct TestEntry
{
    std::string name;
    void (*fn)();
};

static std::vector<TestEntry>& testRegistry()
{
    static std::vector<TestEntry> reg;
    return reg;
}

#define ASSERT_EQ(a, b) \
    do { \
        if ((a) != (b)) { \
            std::cerr << "  [FAIL] " << __FILE__ << ":" << __LINE__ \
                      << "  期望=" << (b) << "  实际=" << (a) << "\n"; \
            throw std::runtime_error("断言失败"); \
        } \
    } while(0)

#define ASSERT_TRUE(expr) \
    do { \
        if (!(expr)) { \
            std::cerr << "  [FAIL] " << __FILE__ << ":" << __LINE__ \
                      << "  表达式为假: " #expr "\n"; \
            throw std::runtime_error("断言失败"); \
        } \
    } while(0)

#define ASSERT_THROW(expr, ExType) \
    do { \
        bool _caught = false; \
        try { expr; } catch (const ExType&) { _caught = true; } catch (...) {} \
        if (!_caught) { \
            std::cerr << "  [FAIL] " << __FILE__ << ":" << __LINE__ \
                      << "  未抛出期望异常 " #ExType "\n"; \
            throw std::runtime_error("断言失败"); \
        } \
    } while(0)

// =====================================================================
// 测试用例
// =====================================================================

// 测试1：空任务列表，应返回空结果
TEST_CASE(Test_RunAsync_EmptyTasks)
{
    std::vector<std::function<int()>> tasks;
    auto results = RunAsync<int>(tasks);
    ASSERT_EQ(results.size(), (size_t)0);
    std::cout << "  [PASS] 空任务列表返回空结果\n";
}

// 测试2：单个任务，结果正确
TEST_CASE(Test_RunAsync_SingleTask)
{
    std::vector<std::function<int()>> tasks = {
        []() { return 42; }
    };
    auto results = RunAsync<int>(tasks);
    ASSERT_EQ(results.size(), (size_t)1);
    ASSERT_EQ(results[0], 42);
    std::cout << "  [PASS] 单个任务返回正确结果\n";
}

// 测试3：多个任务，结果数量与任务数量一致
TEST_CASE(Test_RunAsync_MultipleTasksCount)
{
    std::vector<std::function<int()>> tasks = {
        []() { return 1; },
        []() { return 2; },
        []() { return 3; }
    };
    auto results = RunAsync<int>(tasks);
    ASSERT_EQ(results.size(), (size_t)3);
    std::cout << "  [PASS] 多个任务结果数量正确\n";
}

// 测试4：结果顺序与任务提交顺序一致
TEST_CASE(Test_RunAsync_ResultOrderMatchesTaskOrder)
{
    // TaskA 耗时最长，TaskB 最短，TaskC 居中
    // 无论完成顺序如何，results[0]=1, results[1]=2, results[2]=3
    std::vector<std::function<int()>> tasks = {
        []() { std::this_thread::sleep_for(std::chrono::milliseconds(60)); return 1; },
        []() { std::this_thread::sleep_for(std::chrono::milliseconds(10)); return 2; },
        []() { std::this_thread::sleep_for(std::chrono::milliseconds(30)); return 3; }
    };
    auto results = RunAsync<int>(tasks);
    ASSERT_EQ(results[0], 1);
    ASSERT_EQ(results[1], 2);
    ASSERT_EQ(results[2], 3);
    std::cout << "  [PASS] 结果顺序与任务提交顺序一致\n";
}

// 测试5：任务并发执行（总耗时应远小于串行累加耗时）
TEST_CASE(Test_RunAsync_ParallelExecution)
{
    const int delayMs = 80;
    const int taskCount = 4;
    // 串行应需 4 * 80 = 320ms，并行应约 80ms
    std::vector<std::function<int()>> tasks;
    for (int i = 0; i < taskCount; ++i)
    {
        tasks.emplace_back([delayMs, i]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
            return i;
        });
    }
    auto t0 = std::chrono::steady_clock::now();
    auto results = RunAsync<int>(tasks);
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0).count();

    ASSERT_EQ(results.size(), (size_t)taskCount);
    // 并行耗时应小于串行耗时的一半
    ASSERT_TRUE(elapsed < delayMs * taskCount / 2);
    std::cout << "  [PASS] 任务并发执行，耗时=" << elapsed << "ms（串行应约"
              << delayMs * taskCount << "ms）\n";
}

// 测试6：任务抛出异常时，RunAsync 应将异常传播给调用方
TEST_CASE(Test_RunAsync_ExceptionPropagation)
{
    std::vector<std::function<int()>> tasks = {
        []() -> int { throw std::runtime_error("任务内部错误"); }
    };
    ASSERT_THROW(RunAsync<int>(tasks), std::runtime_error);
    std::cout << "  [PASS] 任务异常正确传播\n";
}

// 测试7：部分任务抛出异常，调用方能捕获
TEST_CASE(Test_RunAsync_PartialExceptionPropagation)
{
    std::vector<std::function<int()>> tasks = {
        []() { return 1; },
        []() -> int { throw std::logic_error("逻辑错误"); },
        []() { return 3; }
    };
    bool caught = false;
    try
    {
        RunAsync<int>(tasks);
    }
    catch (const std::exception&)
    {
        caught = true;
    }
    ASSERT_TRUE(caught);
    std::cout << "  [PASS] 部分任务异常能被捕获\n";
}

// 测试8：返回类型为 std::string
TEST_CASE(Test_RunAsync_StringReturnType)
{
    std::vector<std::function<std::string()>> tasks = {
        []() { return std::string("hello"); },
        []() { return std::string("world"); }
    };
    auto results = RunAsync<std::string>(tasks);
    ASSERT_EQ(results.size(), (size_t)2);
    ASSERT_EQ(results[0], std::string("hello"));
    ASSERT_EQ(results[1], std::string("world"));
    std::cout << "  [PASS] 返回类型 std::string 正确\n";
}

// 测试9：大量任务（压力测试）
TEST_CASE(Test_RunAsync_LargeNumberOfTasks)
{
    const int N = 100;
    std::vector<std::function<int()>> tasks;
    for (int i = 0; i < N; ++i)
    {
        tasks.emplace_back([i]() { return i * i; });
    }
    auto results = RunAsync<int>(tasks);
    ASSERT_EQ(results.size(), (size_t)N);
    for (int i = 0; i < N; ++i)
    {
        ASSERT_EQ(results[i], i * i);
    }
    std::cout << "  [PASS] 大量任务(" << N << "个)结果全部正确\n";
}

// 测试10：任务返回值为 0 或负数（边界值）
TEST_CASE(Test_RunAsync_ZeroAndNegativeValues)
{
    std::vector<std::function<int()>> tasks = {
        []() { return 0; },
        []() { return -1; },
        []() { return -100; }
    };
    auto results = RunAsync<int>(tasks);
    ASSERT_EQ(results[0], 0);
    ASSERT_EQ(results[1], -1);
    ASSERT_EQ(results[2], -100);
    std::cout << "  [PASS] 任务返回零和负数边界值正确\n";
}

// =====================================================================
// 主函数：运行所有测试
// =====================================================================

int main()
{
    std::cout << "========== AsyncTasks 单元测试 ==========\n\n";

    int passed = 0;
    int failed = 0;

    for (auto& entry : testRegistry())
    {
        std::cout << "[测试] " << entry.name << "\n";
        try
        {
            entry.fn();
            ++passed;
        }
        catch (const std::exception& e)
        {
            std::cerr << "  [FAIL] 异常: " << e.what() << "\n";
            ++failed;
        }
        catch (...)
        {
            std::cerr << "  [FAIL] 未知异常\n";
            ++failed;
        }
    }

    std::cout << "\n========== 测试结果 ==========\n";
    std::cout << "通过: " << passed << " / " << (passed + failed) << "\n";
    if (failed > 0)
    {
        std::cout << "失败: " << failed << "\n";
        return 1;
    }
    std::cout << "全部测试通过！\n";
    return 0;
}
