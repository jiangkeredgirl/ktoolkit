/***************************************************************//**
 * \file KLogDllHost.cpp
 * \brief 宿主不包含 KLog，验证五个 DLL 并发接入、重载与退出。
 * \author jiangke
 * \date December 2026
 *******************************************************************/
#include <windows.h>
#include <filesystem>
#include <thread>
#include <vector>
#include <string>
#include <atomic>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
#define CHECK(x)                                                                                                  \
    do                                                                                                            \
    {                                                                                                             \
        if (!(x))                                                                                                 \
        {                                                                                                         \
            std::cerr << "failed line " << __LINE__ << " " << #x << std::endl;                                    \
            return 1;                                                                                             \
        }                                                                                                         \
    } while (false)
using Entry = int(__cdecl *)(unsigned, const char *);
Entry entry(HMODULE m)
{
    return reinterpret_cast<Entry>(GetProcAddress(m, "TestKLog"));
}
/// \brief 不读取跨模块 C++ 状态，独立检查实际文件数量、内容及卸载结果。
int main(int argc, char **argv)
{
    const auto source = fs::absolute("KLogPlugin.dll");
    const auto work =
        fs::absolute("plugins-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()));
    CHECK(fs::create_directory(work));
    fs::current_path(work);
    HMODULE modules[5]{};
    fs::path paths[5];
    for (int i = 0; i < 5; i++)
    {
        paths[i] = work / ("plugin" + std::to_string(i) + ".dll");
        fs::copy_file(source, paths[i]);
        modules[i] = LoadLibraryW(paths[i].c_str());
        CHECK(modules[i] && entry(modules[i]) && GetProcAddress(modules[i], "KLogGetProcessApiV1"));
    }
    CHECK(!fs::exists("klog"));
    const bool manual = argc > 1 && std::string(argv[1]) == "manual";
    if (manual)
        CHECK(entry(modules[3])(1, "chosen") == 1);
    std::atomic<int> ok{0}, ready{0};
    std::vector<std::thread> workers;
    for (int i = 0; i < 100; i++)
        workers.emplace_back([&, i] {
            ++ready;
            while (ready != 100)
                std::this_thread::yield();
            if (entry(modules[i % 5])(0, std::to_string(i).c_str()) == 1)
                ++ok;
        });
    for (auto &t : workers)
        t.join();
    CHECK(ok == 100);
    CHECK(entry(modules[0])(2, "") == 1);
    fs::path files[5], folder;
    int logs = 0;
    for (auto &e : fs::recursive_directory_iterator(manual ? "chosen" : "klog"))
    {
        if (e.path().extension() == ".log")
        {
            const auto filename = e.path().filename().string();
            int index = 0;
            while (index < 5 && filename.find(paths[index].filename().string() + "_") != 0)
                ++index;
            CHECK(index < 5 && files[index].empty());
            files[index] = e.path();
            if (logs++ == 0)
                folder = e.path().parent_path();
            CHECK(e.path().parent_path() == folder);
            std::ifstream stream(e.path());
            int count = 0;
            std::string line;
            while (std::getline(stream, line))
            {
                const auto marker = line.find("plugin marker ");
                if (marker == std::string::npos)
                    continue;
                CHECK(line.find("[" + paths[index].filename().string() + "]") != std::string::npos);
                CHECK(std::stoi(line.substr(marker + 14)) % 5 == index);
                ++count;
            }
            CHECK(count == 20);
        }
    }
    CHECK(logs == 5);
    int pinned = 0, owner = -1;
    for (int i = 0; i < 5; i++)
    {
        CHECK(FreeLibrary(modules[i]));
        if (GetModuleHandleW(paths[i].c_str()))
        {
            owner = i;
            ++pinned;
        }
    }
    CHECK(pinned == 1);
    int peer = (owner + 1) % 5;
    for (int i = 0; i < 100; i++)
    {
        HMODULE m = LoadLibraryW(paths[peer].c_str());
        CHECK(m && entry(m)(0, "reload") == 1);
        CHECK(FreeLibrary(m) && !GetModuleHandleW(paths[peer].c_str()));
    }
    HMODULE m = LoadLibraryW(paths[peer].c_str());
    CHECK(m && entry(m)(2, "") == 1);
    {
        std::ifstream stream(files[peer]);
        int reloads = 0;
        std::string line;
        while (std::getline(stream, line))
            if (line.find("plugin marker reload") != std::string::npos)
                ++reloads;
        CHECK(reloads == 100);
    }
    CHECK(m && entry(m)(1, "other") == 2);
    CHECK(entry(modules[owner])(0, "new generation") == 2);
    CHECK(entry(m)(2, "") == 2);
    CHECK(FreeLibrary(m));
    for (auto &e : fs::recursive_directory_iterator(manual ? "chosen" : "klog"))
        CHECK(e.path().extension() != ".log");
    if (argc == 1 || manual)
        CHECK(entry(modules[owner])(3, "") == 0);
    std::cout << "DLL owner " << owner << " initial manual " << manual << " passed\n";
}
