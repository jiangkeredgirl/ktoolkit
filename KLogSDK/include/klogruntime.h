/***************************************************************//**
 * \file klogruntime.h
 * \brief 进程级日志运行时、异步刷新和目录切换。
 * \author jiangke
 * \date December 2026
 *******************************************************************/
#pragma once
#include "klogprocessapi.h"
#include "klogdump.h"
#include "spdlogwrapper.h"
#include "../../kcommonhpp/kcommonfunction.h"
#include <algorithm>
#include <condition_variable>
#include <fstream>
#include <map>
#include <shared_mutex>

namespace klog_detail
{
inline const std::string &applicationName()
{
#ifdef _WIN32
    static const auto exe = moduleName(nullptr);
#else
    static const auto exe = GetProcessName();
#endif
    return exe;
}
inline const std::string &callerId()
{
#ifdef _WIN32
    static const auto caller = modulePath(self());
    return caller;
#else
    return applicationName();
#endif
}
/** \brief 成功消息仍由 INFO 过滤，展示时将前缀移到等级栏，文件和终端共用相同格式。 */
class RuntimeFormatter final : public spdlog::formatter
{
    spdlog::pattern_formatter normal{"%^[%n][PID %P][%t][%l][%Y-%m-%d %H:%M:%S.%e] %v%$"};
    spdlog::pattern_formatter success{"%^[%n][PID %P][%t][SUCCESS][%Y-%m-%d %H:%M:%S.%e] %v%$"};

  public:
    std::unique_ptr<spdlog::formatter> clone() const override { return std::make_unique<RuntimeFormatter>(); }
    void format(const spdlog::details::log_msg &msg, spdlog::memory_buf_t &dest) override
    {
        if (msg.level != spdlog::level::info || !isSuccess(msg.payload))
            return normal.format(msg, dest);
        auto tagged = msg;
        tagged.payload.remove_prefix(sizeof(successPrefix) - 1);
        success.format(tagged, dest);
        msg.color_range_start = tagged.color_range_start;
        msg.color_range_end = tagged.color_range_end;
    }
};

/// \brief 输出使用原生日志路径，支持 Windows 中文路径。单个后台消费者按消息时间跨日切换。
class Output final : public spdlog::sinks::base_sink<std::mutex>
{
    fs::path dir, file;
    std::string module;
    std::ofstream stream;
    std::mutex completion;
    std::condition_variable ready;
    uint64_t completed = 0;
    bool failed = false;
    void openDay(std::time_t time)
    {
        const auto tm = spdlog::details::os::localtime(time);
        char date[24]{};
        std::strftime(date, sizeof date, "_%Y-%m-%d.log", &tm);
        const auto next = dir / fs::u8path(module + date);
        if (file == next)
            return;
        std::ofstream out(nativePath(next), std::ios::binary | std::ios::app);
        out << "KLog " << module << " PID " << pid() << "\n" << std::flush;
        if (!out)
            throw std::runtime_error("cannot open KLog file");
        stream = std::move(out);
        file = next;
    }
    void sink_it_(const spdlog::details::log_msg &msg) override
    {
        openDay(spdlog::log_clock::to_time_t(msg.time));
        spdlog::memory_buf_t buffer;
        formatter_->format(msg, buffer);
        stream.write(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        if (msg.level >= spdlog::level::err || !executable())
            stream.flush();
        if (!stream)
            throw std::runtime_error("KLog write failed");
    }
    void flush_() override
    {
        stream.flush();
        std::lock_guard<std::mutex> guard(completion);
        failed = !stream;
        ++completed;
        ready.notify_all();
    }

  public:
    Output(const fs::path &folder, const std::string &name) : dir(folder), module(name)
    {
        openDay(std::time(nullptr));
    }
    /// \brief 屏障返回时后台线程可能仍持有旧 logger
    /// 的最后一个引用，必须显式释放文件句柄。
    void close()
    {
        std::lock_guard<std::mutex> guard(mutex_);
        stream.close();
    }
    fs::path filename()
    {
        std::lock_guard<std::mutex> guard(mutex_);
        return file;
    }
    /** \brief 仅由持有运行时独占锁的调用方发起刷新。单消费者保证此前的消息已处理。
     *  \return 刷新失败时禁止删除该代目录。
     */
    bool drain(spdlog::logger &writer)
    {
        std::unique_lock<std::mutex> wait(completion);
        auto ticket = completed + 1;
        wait.unlock();
        writer.flush();
        wait.lock();
        ready.wait(wait, [&] { return completed >= ticket; });
        return !failed;
    }
};

#ifdef _WIN32
/** \brief 所有模块共用一把锁完成终端绑定、字体设置、Unicode 输出和颜色恢复。 */
class Console final : public spdlog::sinks::base_sink<std::mutex>
{
    HANDLE screen = nullptr;
    HANDLE redirected = nullptr;
    std::unique_ptr<Resource> owned;

    /** \brief 仅为新建的传统控制台设置 Windows Terminal 默认字体，伪控制台由宿主管理。
     *  \return 成功或无需设置时返回零，失败返回 Win32 错误码。
     */
    DWORD configureFont() const
    {
        const HWND window = GetConsoleWindow();
        wchar_t className[64]{};
        if (!window || !GetClassNameW(window, className, 64) || lstrcmpW(className, L"ConsoleWindowClass") != 0)
            return ERROR_SUCCESS;

        // 中文代码页会让传统控制台把 Cascadia Mono 替换成新宋体。
        const UINT dpi = GetDpiForWindow(window);
        CONSOLE_FONT_INFOEX font{};
        font.cbSize = sizeof(font);
        font.dwFontSize.Y = static_cast<SHORT>(MulDiv(12, dpi ? dpi : 96, 72));
        font.FontFamily = FF_MODERN | TMPF_TRUETYPE | TMPF_VECTOR;
        font.FontWeight = FW_NORMAL;
        wcscpy_s(font.FaceName, L"Cascadia Mono");
        if (!SetConsoleOutputCP(CP_UTF8) || !SetCurrentConsoleFontEx(screen, FALSE, &font))
            return GetLastError();
        return ERROR_SUCCESS;
    }

    void sink_it_(const spdlog::details::log_msg &msg) override
    {
        const bool redirect = redirected && msg.level >= spdlog::level::info;
        if (!screen && !redirect)
            return;
        spdlog::memory_buf_t text;
        formatter_->format(msg, text);
        DWORD written = 0;
        if (redirect)
            WriteFile(redirected, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
        if (!screen)
            return;
        const auto size = static_cast<int>(text.size());
        const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), size, nullptr, 0);
        std::wstring wide(length, L'\0');
        if (!length || !MultiByteToWideChar(CP_UTF8, 0, text.data(), size, wide.data(), length))
            return;
        constexpr WORD red = FOREGROUND_RED, green = FOREGROUND_GREEN, blue = FOREGROUND_BLUE;
        constexpr WORD bright = FOREGROUND_INTENSITY;
        constexpr WORD white = red | green | blue | bright;
        constexpr WORD colors[] = {bright, green | blue, white, red | green | bright, red | bright,
                                   BACKGROUND_RED | white};
        CONSOLE_SCREEN_BUFFER_INFO info{};
        bool changed = false;
        if (GetConsoleScreenBufferInfo(screen, &info))
        {
            const WORD background = msg.level == spdlog::level::critical ? 0 : info.wAttributes & 0xf0;
            const auto color = msg.level == spdlog::level::info && isSuccess(msg.payload) ? green : colors[msg.level];
            changed = SetConsoleTextAttribute(screen, background | color) != 0;
        }
        WriteConsoleW(screen, wide.data(), static_cast<DWORD>(length), &written, nullptr);
        if (changed)
            SetConsoleTextAttribute(screen, info.wAttributes);
    }
    void flush_() override {}

  public:
    Console()
    {
        const auto output = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode = 0;
        if (GetConsoleMode(output, &mode))
            screen = output;
        else if (output && output != INVALID_HANDLE_VALUE)
            redirected = output;
    }
    /// \brief GUI 的 AllocConsole 晚于日志自动初始化。只替换屏幕句柄，不追加输出通道。
    DWORD bind(bool newlyAllocated, DWORD &fontError)
    {
        std::lock_guard<std::mutex> guard(mutex_);
        auto handle = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                  nullptr, OPEN_EXISTING, 0, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
            return GetLastError();
        owned = std::make_unique<Resource>(handle);
        screen = handle;
        fontError = newlyAllocated ? configureFont() : ERROR_SUCCESS;
        return ERROR_SUCCESS;
    }
};
#endif

/** \brief 仅当选模块构建 Runtime。所有业务写入共享锁，配置切换和关闭独占锁。 */
class Runtime
{
    using Level = spdlog::level::level_enum;
    std::shared_mutex gate;
    Directory directory;
    fs::path current;
    std::shared_ptr<spdlog::details::thread_pool> pool;
    struct Channel
    {
        std::string name;
        std::shared_ptr<spdlog::logger> writer;
        std::shared_ptr<Output> output;
    };
    using Channels = std::map<std::string, Channel, std::less<>>;
    Channels channels;
#ifdef _WIN32
    std::shared_ptr<Console> console = std::make_shared<Console>();
#endif
    std::map<std::string, std::string> moduleNames;
    uint64_t generation = 0;
    uint32_t initializations = 0;
    bool asynchronous = true, closed = false;
    Level threshold = spdlog::level::trace;

    /** \brief 用模块完整路径区分不同 DLL，仅将文件名用于输出。由运行时独占锁保护。
     *  \details 同名模块按首次接入顺序追加编号。切换目录或重载模块时保留原编号。
     */
    const std::string &outputName(const std::string &id)
    {
        if (auto it = moduleNames.find(id); it != moduleNames.end())
            return it->second;
        const auto base = pathUtf8(fs::u8path(id).filename());
        if (base.empty() || base == "." || base == ".." || base.find_first_of("/\\:") != std::string::npos)
            throw std::invalid_argument("invalid KLog module");
        auto name = base;
        unsigned number = 2;
        while (std::any_of(moduleNames.begin(), moduleNames.end(),
                           [&](const auto &item) { return sameModuleFilename(name, item.second); }))
            name = base + "_" + std::to_string(number++);
        return moduleNames.emplace(id, std::move(name)).first->second;
    }

    /// \brief 为新模块创建独立文件和输出通道。所有异步通道复用进程的单消费者队列。
    Channel &attach(Channels &dest, const fs::path &folder, const std::string &id, Level level, bool async)
    {
        if (auto it = dest.find(id); it != dest.end())
            return it->second;
        const auto &name = outputName(id);
        auto sink = std::make_shared<Output>(folder, name);
#ifndef _WIN32
        auto console = std::make_shared<ColorConsole>();
        console->set_level(isatty(STDOUT_FILENO) ? spdlog::level::trace : spdlog::level::info);
        console->set_color(spdlog::level::trace, "\033[90m");
        console->set_color(spdlog::level::critical, "\033[97;41m");
#endif
        std::vector<spdlog::sink_ptr> sinks{console, sink};
        std::shared_ptr<spdlog::logger> logger;
        if (async)
        {
            if (!pool)
                pool = std::make_shared<spdlog::details::thread_pool>(819200, 1);
            logger = std::make_shared<spdlog::async_logger>("default_logger", sinks.begin(), sinks.end(),
                                                           pool, spdlog::async_overflow_policy::block);
        }
        else
            logger = std::make_shared<spdlog::logger>("default_logger", sinks.begin(), sinks.end());
        logger->set_level(level);
        logger->set_formatter(std::make_unique<RuntimeFormatter>());
        return dest.emplace(id, Channel{name, std::move(logger), std::move(sink)}).first->second;
    }

    /// \brief 任一模块发起的刷新都覆盖进程内全部文件，不能因单个失败跳过其他通道。
    bool drainAll()
    {
        bool ok = true;
        for (auto &[id, channel] : channels)
            if (!channel.output->drain(*channel.writer))
                ok = false;
        return ok;
    }

    void closeAll()
    {
        for (auto &[id, channel] : channels)
            channel.output->close();
        channels.clear();
    }

    /** \brief 先构造可写目标，再排空旧队列并切换。只有 Reset 允许删除前一代。
     *  \param name 根目录或单层子目录名称，均按 UTF-8 解释。
     */
    void configure(const std::string &name, Level level, bool async, bool switching)
    {
        Directory next;
        fs::path folder;
        if (switching)
        {
            auto sub = fs::u8path(name);
            if (name.empty() || name.find_first_of("/\\:") != std::string::npos || name.back() == '.' ||
                name.back() == ' ' || sub.has_parent_path())
                throw std::invalid_argument("invalid KLog subdirectory");
            folder = directory.path / fs::u8path(token() + "-" + name);
            if (!fs::create_directory(nativePath(folder)))
                throw std::runtime_error("cannot create KLog subdirectory");
            directory.children.insert(folder.filename());
        }
        else
        {
            next = Directory::create(name, applicationName(), directory.path);
            folder = next.path;
        }
        try
        {
            Channels candidate;
            attach(candidate, folder, callerId(), level, async);
            if (!drainAll())
                throw std::runtime_error("failed to flush old log");
            if (!switching)
                KLogDump::Generate(pathUtf8(nativePath(next.path / "crash")));
            closeAll();
            channels.swap(candidate);
            current = std::move(folder);
            threshold = level;
            asynchronous = async;
        }
        catch (...)
        {
            if (!switching)
                next.erase();
            throw;
        }
        if (!switching)
        {
            auto old = std::move(directory);
            directory = std::move(next);
            if (!generation)
                ++initializations;
            ++generation;
            if (!old.path.empty() && !old.erase())
            {
                // 即使新日志等级屏蔽警告，也向标准错误报告未清理的目录。
                const auto retained = pathUtf8(old.path);
                std::fprintf(stderr, "KLog retained previous instance: %s\n", retained.c_str());
                channels.begin()->second.writer->warn("KLog retained previous instance: {}", retained);
            }
        }
    }

  public:
    /// \brief 对已经格式化的消息进行复制，异步队列不保存调用方 DLL 的地址。
    void write(int32_t level, const char *module, const char *data, uint64_t length)
    {
        if (!module || !*module)
            return;
        auto emitMessage = [&](Channel &channel) {
            spdlog::string_view_t payload(data, static_cast<size_t>(length));
            if (level == spdlog::level::info && isSuccess(payload))
            {
                payload.remove_prefix(sizeof(successPrefix) - 1);
                channel.writer->info("{}[{}] {}", successPrefix, channel.name, payload);
            }
            else
                channel.writer->log(static_cast<Level>(level), "[{}] {}", channel.name, payload);
        };
        {
            std::shared_lock<std::shared_mutex> guard(gate);
            if (channels.empty() || level < threshold || level >= spdlog::level::off)
                return;
            if (auto it = channels.find(module); it != channels.end())
                return emitMessage(it->second);
        }
        // 首次写入才创建模块文件。换锁期间可能发生重置、等级调整或关闭。
        std::unique_lock<std::shared_mutex> guard(gate);
        if (!channels.empty() && level >= threshold)
            emitMessage(attach(channels, current, module, threshold, asynchronous));
    }
    /// \brief 配置、查询与刷新共享同一状态机。字符串返回所需字节数（含末尾零）。
    int64_t request(Command op, const char *arg, int32_t value, int32_t async, char *buffer, uint64_t capacity)
    {
        std::unique_lock<std::shared_mutex> guard(gate);
        if (closed)
            return -1;
        if (value < 0 || value > spdlog::level::off)
            return -1;
        if (op == Command::Reset)
        {
            configure(arg, static_cast<Level>(value), async != 0, false);
            return 0;
        }
        if (op == Command::Count)
            return initializations;
        if (channels.empty() && op == Command::Shutdown)
        {
            closed = true;
            return 0;
        }
        if (channels.empty())
            configure("./klog", threshold, true, false);
        std::string text;
        switch (op)
        {
        case Command::Start:
            return 0;
#ifdef _WIN32
        case Command::BindConsole:
        case Command::BindNewConsole:
        {
            DWORD fontError = ERROR_SUCCESS;
            const DWORD result = console->bind(op == Command::BindNewConsole, fontError);
            if (fontError)
                channels.begin()->second.writer->warn("KLog cannot set console font, Win32 error {}", fontError);
            return result;
        }
#endif
        case Command::Switch:
            configure(arg, threshold, asynchronous, true);
            return 0;
        case Command::Flush:
            return drainAll() ? 0 : -1;
        case Command::Shutdown:
            drainAll();
            closed = true;
            closeAll();
            pool.reset();
            return 0;

        case Command::Generation:
            return generation;
        case Command::Level:
            return threshold;
        case Command::SetLevel:
            threshold = static_cast<Level>(value);
            for (auto &[id, channel] : channels)
                channel.writer->set_level(threshold);
            return 0;
        case Command::Root:
            text = pathUtf8(directory.root);
            break;
        case Command::Instance:
            text = pathUtf8(directory.path);
            break;
        case Command::Current:
            text = pathUtf8(current);
            break;
        case Command::File:
        {
            auto &channel = attach(channels, current, arg && *arg ? std::string(arg) : callerId(), threshold, asynchronous);
            text = pathUtf8(nativePath(channel.output->filename()));
            break;
        }
        case Command::Id:
            text = directory.uuid;
            break;
        default:
            return -1;
        }
        if (buffer && capacity > text.size())
            std::memcpy(buffer, text.c_str(), text.size() + 1);
        return static_cast<int64_t>(text.size() + 1);
    }
};

/// \brief DLL 所有者固定至进程结束。禁止在 DLL_PROCESS_DETACH 中等待已经终止的工作线程。
inline Runtime &runtime()
{
    if (executable())
    {
        static Runtime instance;
        return instance;
    }
    // Windows 会先终止其他线程再执行进程卸载回调；此时 join 会死锁。显式 Shutdown 负责释放队列。
    static Runtime *const pinnedRuntime = new Runtime;
    return *pinnedRuntime;
}
inline void send(int32_t level, const char *module, const char *data, uint64_t size) noexcept
{
    try
    {
        runtime().write(level, module, data, size);
    }
    catch (...)
    {
        std::fputs("KLog write failed\n", stderr);
    }
}
inline int64_t manage(Command op, const char *arg, int32_t level, int32_t async, char *buffer,
                      uint64_t size) noexcept
{
    try
    {
        return runtime().request(op, arg, level, async, buffer, size);
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "KLog operation failed: %s\n", e.what());
    }
    catch (...)
    {
        std::fputs("KLog operation failed\n", stderr);
    }
    return -1;
}
inline const Api &processApi()
{
    static const Api local{sizeof(Api), 1, send, manage};
    static const Api *api = nullptr;
    static std::once_flag discovered;
    std::call_once(discovered, [] { api = elect(&local); });
    return *api;
}
} // namespace klog_detail
