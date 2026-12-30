/***************************************************************//**
 * \file KLogIsolation.cpp
 * \brief 验证日志的多进程、多线程与目录清理隔离。
 * \author jiangke
 * \date December 2026
 *******************************************************************/
#include "klogspd.h"
#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <system_error>
#include <thread>
#include <vector>
#include <iostream>
#include <map>
#include <set>
namespace fs = std::filesystem;
#define CHECK(x)                                                                                                  \
    do                                                                                                            \
    {                                                                                                             \
        if (!(x))                                                                                                 \
        {                                                                                                         \
            std::cerr << "failure " << __LINE__ << " " << #x << std::endl;                                        \
            return 1;                                                                                             \
        }                                                                                                         \
    } while (false)
using Log = KSpdlog;
static fs::path instance()
{
    return fs::u8path(Log::GetInstanceLogDir());
}
static bool reset(const fs::path &root, bool async = true)
{
    return !!Log::InitLog(root.u8string(), spdlog::level::trace, async);
}
static std::string readFile(const fs::path &file)
{
    std::ifstream input(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), {}};
}
/** \brief Windows 标记删除后，其他共享句柄可能暂时阻止查询或延迟目录消失。
 *  \param path 已请求删除的旧日志路径。
 *  \return 仅在明确确认路径不存在时返回 true，拒绝访问不能作为删除成功的依据。
 */
static bool waitForRemoval(const fs::path &path)
{
    using namespace std::chrono;
    const auto deadline = steady_clock::now() + seconds(1);
    std::error_code ec;
    for (;;)
    {
        if (!fs::exists(path, ec) && !ec)
            return true;
        if ((ec && ec.value() != ERROR_ACCESS_DENIED && ec.value() != ERROR_SHARING_VIOLATION &&
             ec.value() != ERROR_DELETE_PENDING) || steady_clock::now() >= deadline)
        {
            std::cerr << "KLog removal check failed: " << path.u8string() << " ("
                      << (ec ? ec.message() : "still exists") << ")\n";
            return false;
        }
        std::this_thread::sleep_for(milliseconds(5));
    }
}
/// \brief 目录来源、句柄身份、嵌套实例、删除失败与回滚验证。
int directories(const fs::path &work)
{
    auto root = work / L"中文 日志";
    CHECK(reset(root));
    auto first = instance();
    CHECK(!fs::exists(first / ".klog_owner"));
    using Directory = klog_detail::Directory;
    CHECK(Directory::instanceName(first.filename()));
    CHECK(first.filename().string().size() == sizeof("KLogIsolation.exe_20261230_18.59.09.674") - 1);
    CHECK(Directory::instanceName("SplashUI.exe_108812_18.59.09.674_467b09d0a31af5c6aa609392a34a6ba2"));
    CHECK(!Directory::instanceName("SplashUI.exe_20261230_18.59.09"));
    std::tm local{};
    local.tm_year = 2026 - 1900;
    local.tm_mon = 11;
    local.tm_mday = 30;
    local.tm_hour = 23;
    local.tm_min = local.tm_sec = 59;
    local.tm_isdst = -1;
    const auto stamp = std::chrono::system_clock::from_time_t(std::mktime(&local)) + std::chrono::milliseconds(999);
    const auto base = fs::canonical(root);
    const auto a = Directory::reserveInstance(base, "SplashUI.exe", stamp);
    const auto b = Directory::reserveInstance(base, "SplashUI.exe", stamp);
    CHECK(a == base / "2026-12-30" / "SplashUI.exe_20261230_23.59.59.999");
    CHECK(b == base / "2026-12-31" / "SplashUI.exe_20261231_00.00.00.000");
    CHECK(fs::is_directory(a) && fs::is_directory(b));
    auto sentinel = root / "foreign.txt";
    std::ofstream(sentinel) << "preserve";
    CHECK(!reset(first / "child"));
    CHECK(!reset(sentinel));
    CHECK(!Log::SwitchLogFile("../escape"));
    CHECK(instance() == first);
    auto stale = fs::u8path(Log::GetCurrentLogFile());
    LOG_INFO("中文测试 {}", 42);
    Log::FlushLog();
    CHECK(readFile(stale).find("中文测试 42") != std::string::npos);
    CHECK(Log::SwitchLogFile("session"));
    CHECK(fs::exists(fs::u8path(Log::GetCurrentLogFile())));
    CHECK(fs::exists(stale));
    // 模拟索引服务以共享删除方式持有旧目录，最后一个句柄关闭前删除可能尚未完成。
    auto held = std::make_unique<klog_detail::LockedPath>(first, false, true);
    CHECK(reset(root, false));
    auto release = std::async(std::launch::async, [held = std::move(held)]() mutable {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        held.reset();
    });
    CHECK(waitForRemoval(first) && fs::exists(instance()) && readFile(sentinel) == "preserve");
    release.get();
    first = instance();
    auto peer = klog_detail::Directory::create(root.u8string(), "peer", {});
    CHECK(!reset(peer.path / "child"));
    auto nested = klog_detail::nativePath(first / "crash" / peer.path.filename());
    fs::rename(peer.path, nested);
    std::ofstream(nested / "sentinel") << "keep";
    CHECK(reset(root) && readFile(nested / "sentinel") == "keep");
    first = instance();
    auto busy = first / "busy.txt";
    std::ofstream(busy) << "do not delete";
    HANDLE h = CreateFileW(busy.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(h != INVALID_HANDLE_VALUE);
    CHECK(reset(root) && fs::exists(first / "crash"));
    CloseHandle(h);
    CHECK(readFile(busy) == "do not delete");
    first = instance();
    auto foreign = work / "outside";
    CHECK(fs::create_directory(foreign));
    std::ofstream(foreign / "sentinel") << "keep";
    if (CreateSymbolicLinkW((first / "link").c_str(), foreign.c_str(), SYMBOLIC_LINK_FLAG_DIRECTORY | 0x2) ||
        CreateSymbolicLinkW((first / "link").c_str(), foreign.c_str(), SYMBOLIC_LINK_FLAG_DIRECTORY))
    {
        CHECK(reset(root) && fs::exists(first / "crash"));
        CHECK(readFile(foreign / "sentinel") == "keep");
    }
    else
    {
        // 未授予符号链接权限时，用本地 NTFS 目录联接验证相同的重解析点保护。
        // 通过子进程的当前目录和固定的相对路径传递参数，不拼入任何外部路径。
        auto redirect = first / "junction";
        std::wstring cmd =
            L"powershell.exe -NoProfile -NonInteractive -Command \"New-Item -ItemType Junction -Path junction "
            L"-Target (Resolve-Path ../../../outside).Path -ErrorAction Stop | Out-Null\"";
        wchar_t system[MAX_PATH]{};
        CHECK(GetSystemDirectoryW(system, MAX_PATH));
        auto shell = fs::path(system) / L"WindowsPowerShell/v1.0/powershell.exe";
        STARTUPINFOW si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        CHECK(CreateProcessW(shell.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                             first.c_str(), &si, &pi));
        CloseHandle(pi.hThread);
        CHECK(WaitForSingleObject(pi.hProcess, 15000) == WAIT_OBJECT_0);
        CloseHandle(pi.hProcess);
        CHECK(fs::equivalent(redirect, foreign));
        CHECK(reset(root) && fs::exists(first / "crash"));
        CHECK(readFile(foreign / "sentinel") == "keep");
        std::cout << "junction isolation passed\n";
    }
    // 将原目录改名，在相同路径创建替代目录。文件 ID 必须仍能阻止误删。
    auto d = klog_detail::Directory::create(root.u8string(), "dummy", {});
    auto moved = work / "moved";
    fs::rename(d.path, moved);
    fs::create_directory(d.path);
    std::ofstream(d.path / "sentinel") << "keep";
    CHECK(!d.erase() && readFile(d.path / "sentinel") == "keep" && fs::exists(moved));
    return 0;
}
/// \brief 多进程同步启动，重建日志时互相保留标记，父进程验证全部子进程的结果。
int multiprocess(const fs::path &work)
{
    std::vector<PROCESS_INFORMATION> children;
    auto exe = fs::absolute("KLogIsolation.exe");
    for (int i = 0; i < 10; i++)
    {
        STARTUPINFOW startup{};
        startup.cb = sizeof startup;
        PROCESS_INFORMATION proc{};
        auto cmd = L"\"" + exe.wstring() + L"\" child";
        CHECK(CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                             work.c_str(), &startup, &proc));
        CloseHandle(proc.hThread);
        children.push_back(proc);
    }
    for (auto proc : children)
    {
        CHECK(WaitForSingleObject(proc.hProcess, 120000) == WAIT_OBJECT_0);
        DWORD code = 1;
        GetExitCodeProcess(proc.hProcess, &code);
        CloseHandle(proc.hProcess);
        CHECK(code == 0);
    }
    std::set<std::string> ids;
    int logs = 0;
    for (auto &f : fs::recursive_directory_iterator(work / "klog"))
    {
        if (f.path().filename() == "sentinel")
            ids.insert(readFile(f.path()));
        if (f.path().extension() == ".log")
        {
            CHECK(readFile(f.path()).find("child finished") != std::string::npos);
            ++logs;
        }
    }
    CHECK(ids.size() == 10 && logs == 10);
    return 0;
}
/// \brief 核对百万条消息的唯一编号，并发执行主动重新配置和会话切换。
int threads(const fs::path &work)
{
    CHECK(reset(work));
    std::vector<std::thread> threads;
    for (int n = 0; n < 100; n++)
        threads.emplace_back([n] {
            for (int j = 0; j < 10000; j++)
                LOG_DEBUG("item={}", n * 10000 + j);
        });
    for (auto &thread : threads)
        thread.join();
    Log::FlushLog();
    std::ifstream f(fs::u8path(Log::GetCurrentLogFile()));
    std::vector<bool> found(1000000);
    std::string line;
    int count = 0;
    while (std::getline(f, line))
    {
        auto pos = line.find("item=");
        if (pos == std::string::npos)
            continue;
        auto index = std::stoul(line.substr(pos + 5));
        CHECK(index < found.size() && !found[index]);
        found[index] = true;
        ++count;
    }
    f.close();
    CHECK(count == 1000000);
    threads.clear();
    std::atomic<bool> stop{false};
    for (int i = 0; i < 4; i++)
        threads.emplace_back([&] {
            while (!stop)
            {
                LOG_DEBUG("parallel");
                Sleep(1);
            }
        });
    bool ok = true;
    for (int i = 0; i < 100 && ok; i++)
    {
        auto old = instance();
        ok = Log::SwitchLogFile("session") && reset(work) && waitForRemoval(old);
    }
    stop = true;
    for (auto &thread : threads)
        thread.join();
    CHECK(ok && Log::GetInitCount() == 1 && Log::GetGeneration() == 102);
    return 0;
}
/** \brief 在独立控制台读取实际字符和颜色，验证延迟绑定、单次输出和文件纯文本。 */
int consoleColors()
{
    FreeConsole();
    CHECK(AllocConsole());
    klog_detail::Resource screen(CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr));
    CHECK(screen.h != INVALID_HANDLE_VALUE);
    const auto window = GetConsoleWindow();
    wchar_t className[64]{};
    const bool classic = window && GetClassNameW(window, className, 64) &&
                         lstrcmpW(className, L"ConsoleWindowClass") == 0;
    if (classic)
        CHECK(SetConsoleOutputCP(437));
    const UINT originalCP = GetConsoleOutputCP();
    CHECK(Log::BindConsole() == 0 && GetConsoleOutputCP() == originalCP);
    CHECK(Log::BindConsole(Log::ConsoleMode::NewlyAllocated) == 0);
    CHECK(GetConsoleOutputCP() == (classic ? CP_UTF8 : originalCP));
    CONSOLE_FONT_INFOEX configured{}, rebound{};
    configured.cbSize = rebound.cbSize = sizeof(configured);
    CHECK(GetCurrentConsoleFontEx(screen.h, FALSE, &configured));
    CHECK(Log::BindConsole() == 0);
    CHECK(GetCurrentConsoleFontEx(screen.h, FALSE, &rebound));
    CHECK(lstrcmpW(configured.FaceName, rebound.FaceName) == 0 &&
          configured.dwFontSize.Y == rebound.dwFontSize.Y && configured.FontWeight == rebound.FontWeight);
    CONSOLE_SCREEN_BUFFER_INFO before{}, after{};
    CHECK(GetConsoleScreenBufferInfo(screen.h, &before));
    LOG_TRACE("colorTrace");
    LOG_DEBUG("colorDebug");
    LOG_INFO("colorInfo");
    LOG_SUCCESS("greenDirect {}", 42);
    LOGGER_SUCCESS(spdlog::default_logger(), "greenTarget");
    LOGGERNAME_SUCCESS("default_logger", "greenNamed");
    LOG_INFO("[SUCCESS] stillWhite");
    Log::SetLogLevel(spdlog::level::warn);
    LOG_SUCCESS("filteredSuccess");
    Log::SetLogLevel(spdlog::level::trace);
    LOG_WARN("colorWarn 中文");
    LOG_ERROR("colorError");
    spdlog::critical("colorCritical");
    Log::FlushLog();
    CHECK(GetConsoleScreenBufferInfo(screen.h, &after));
    CHECK(after.wAttributes == before.wAttributes);
    const COORD size{after.dwSize.X, static_cast<SHORT>(after.dwCursorPosition.Y + 1)};
    SMALL_RECT rect{0, 0, static_cast<SHORT>(size.X - 1), after.dwCursorPosition.Y};
    std::vector<CHAR_INFO> cells(size.X * size.Y);
    CHECK(ReadConsoleOutputW(screen.h, cells.data(), size, {0, 0}, &rect));
    std::wstring text;
    std::vector<WORD> attrs;
    for (const auto &cell : cells)
    {
        // 宽字符的两个屏幕单元对应一个 Unicode 字符。
        if (cell.Attributes & COMMON_LVB_TRAILING_BYTE)
            continue;
        text += cell.Char.UnicodeChar;
        attrs.push_back(cell.Attributes);
    }
    const auto file = readFile(fs::u8path(Log::GetCurrentLogFile()));
    CHECK(file.find('\x1b') == std::string::npos && file.find("colorWarn 中文") != std::string::npos);
    CHECK(file.find("filteredSuccess") == std::string::npos && text.find(L"filteredSuccess") == std::wstring::npos);
    for (const auto *marker : {"greenDirect 42", "greenTarget", "greenNamed"})
    {
        const auto pos = file.find(marker);
        CHECK(pos != std::string::npos && file.find(marker, pos + 1) == std::string::npos);
        const auto start = file.rfind('\n', pos) + 1;
        const auto line = file.substr(start, pos - start);
        CHECK(line.find("[SUCCESS]") != std::string::npos && line.find("[info]") == std::string::npos);
    }
    for (const auto &[marker, color] : std::map<std::wstring, WORD>{
             {L"colorTrace", 8}, {L"colorDebug", 3}, {L"colorInfo", 15},
             {L"greenDirect 42", 2}, {L"greenTarget", 2}, {L"greenNamed", 2}, {L"stillWhite", 15},
             {L"colorWarn", 14}, {L"colorError", 12}, {L"colorCritical", 0x4f}})
    {
        const auto pos = text.find(marker);
        CHECK(pos != std::wstring::npos && text.find(marker, pos + 1) == std::wstring::npos);
        CHECK((attrs[pos] & (color == 0x4f ? 0xff : 0xf)) == color);
    }
    CHECK(text.find(L"中文") != std::wstring::npos);
    return 0;
}
int main(int argc, char **argv)
{
    CHECK(argc == 2 && Log::GetInitCount() == 1 && Log::GetGeneration() == 1);
    std::string mode = argv[1];
    if (mode == "console")
        return consoleColors();
    if (mode == "child")
    {
        auto old = instance();
        CHECK(reset("./klog") && waitForRemoval(old));
        std::ofstream(instance() / "sentinel") << Log::GetInstanceId();
        LOG_INFO("child finished");
        return 0;
    }
    auto path = fs::absolute("verify-" + Log::GetInstanceId());
    CHECK(fs::create_directory(path));
    if (mode == "directories")
        return directories(path);
    if (mode == "processes")
        return multiprocess(path);
    if (mode == "threads")
        return threads(path);
    if (mode == "mixed")
    {
        auto m = LoadLibraryW(L"KLogPlugin.dll");
        CHECK(m);
        auto fn = reinterpret_cast<int(__cdecl *)(unsigned, const char *)>(GetProcAddress(m, "TestKLog"));
        CHECK(fn && fn(0, "from DLL") == 1);
        LOG_INFO("from EXE");
        Log::FlushLog();
        auto exeFile = fs::u8path(Log::GetCurrentLogFile());
        auto suffix = exeFile.filename().string().substr(std::string("KLogIsolation.exe").size());
        auto dllFile = exeFile.parent_path() / ("KLogPlugin.dll" + suffix);
        CHECK(fn(4, dllFile.u8string().c_str()) == 1);
        CHECK(readFile(exeFile).find("from EXE") != std::string::npos);
        CHECK(readFile(exeFile).find("from DLL") == std::string::npos);
        CHECK(readFile(dllFile).find("from DLL") != std::string::npos);
        CHECK(readFile(dllFile).find("from EXE") == std::string::npos);
        // 两个目录下的同名 DLL 不得写进同一个文件。
        auto copy = path / "KLogPlugin.dll";
        CHECK(fs::copy_file(fs::absolute("KLogPlugin.dll"), copy));
        auto second = LoadLibraryW(copy.c_str());
        CHECK(second && second != m);
        auto peer = reinterpret_cast<decltype(fn)>(GetProcAddress(second, "TestKLog"));
        CHECK(peer && peer(0, "second DLL") == 1);
        auto secondFile = exeFile.parent_path() / ("KLogPlugin.dll_2" + suffix);
        CHECK(peer(4, secondFile.u8string().c_str()) == 1);
        CHECK(FreeLibrary(second));
        Log::FlushLog();
        CHECK(readFile(secondFile).find("second DLL") != std::string::npos);
        CHECK(readFile(dllFile).find("second DLL") == std::string::npos);
        CHECK(Log::SwitchLogFile("session") && fn(0, "session marker") == 1);
        Log::FlushLog();
        CHECK(readFile(fs::u8path(Log::GetCurrentLogDir()) / dllFile.filename()).find("session marker") != std::string::npos);
        CHECK(readFile(dllFile).find("session marker") == std::string::npos);
        CHECK(fn(1, path.u8string().c_str()) == 2);
        CHECK(waitForRemoval(exeFile) && waitForRemoval(dllFile));
        CHECK(fn(0, "queued before unload") == 2);
        CHECK(FreeLibrary(m));
        CHECK(!GetModuleHandleW(L"KLogPlugin.dll") && Log::GetGeneration() == 2);
        LOG_INFO("after DLL unloaded");
        Log::FlushLog();
        CHECK(readFile(instance() / dllFile.filename()).find("queued before unload") != std::string::npos);
        CHECK(readFile(fs::u8path(Log::GetCurrentLogFile())).find("after DLL unloaded") != std::string::npos);
        return 0;
    }
    return 1;
}
