/***************************************************************//**
 * \file klogspd.h
 * \brief 纯头文件日志接口与模块内日志转发器。
 * \author jiangke
 * \date December 2026
 *******************************************************************/
#pragma once
#include "klogruntime.h"

namespace klog_detail
{
/** \brief 模块本地的无文件转发器。仅在本模块格式化，进程接口从不返回 C++ 对象。 */
class Forward final : public spdlog::sinks::sink
{
  public:
    void log(const spdlog::details::log_msg &message) override
    {
        processApi().write(message.level, callerId().c_str(), message.payload.data(), message.payload.size());
    }
    void flush() override { processApi().request(Command::Flush, "", 0, 0, nullptr, 0); }
    void set_pattern(const std::string &) override {}
    void set_formatter(std::unique_ptr<spdlog::formatter>) override {}
};
/// \brief 保持原 InitLog 返回类型，仅代理写入和刷新。进程级配置通过 KSpdlog 调整。
inline std::shared_ptr<spdlog::logger> proxy()
{
    static auto local = [] {
        auto logger = std::make_shared<spdlog::logger>("default_logger", std::make_shared<Forward>());
        logger->set_level(spdlog::level::trace);
        return logger;
    }();
    return local;
}
inline int64_t call(Command op, const std::string &arg = {}, int level = 0, bool async = true, char *out = nullptr,
                    size_t n = 0) noexcept
{
    try
    {
        return processApi().request(op, arg.c_str(), level, async, out, n);
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "KLog discovery failed: %s\n", e.what());
        return -1;
    }
    catch (...)
    {
        return -1;
    }
}
/// \brief 每个调用模块仅缓存转发入口，实际初始化与主动切换由同一所有者串行执行。
inline std::shared_ptr<spdlog::logger> endpoint()
{
    static const bool connected = [] {
        if (call(Command::Start) < 0)
            throw std::runtime_error("KLog unavailable");
        return true;
    }();
    (void)connected;
    return proxy();
}
inline std::shared_ptr<spdlog::logger> logTarget() noexcept
{
    try
    {
        return endpoint();
    }
    catch (...)
    {
        return {};
    }
}
inline std::string query(Command op, const std::string &arg = {})
{
    std::string value(256, 0);
    for (;;)
    {
        auto count = call(op, arg, 0, false, value.data(), value.size());
        if (count <= 0)
            return {};
        if (static_cast<size_t>(count) <= value.size())
        {
            value.resize(count - 1);
            return value;
        }
        value.resize(count);
    }
}
/// \brief EXE 在进程启动时自动接入。DLL 静态构造阶段不进行选举、建线程或文件操作。
struct Bootstrap
{
    bool active = false;
    Bootstrap()
    {
        if (!executable())
            return;
        auto logger = logTarget();
        if (!logger)
            return;
        spdlog::set_default_logger(logger);
        spdlog::flush_every(std::chrono::seconds(3));
        active = true;
    }
    ~Bootstrap()
    {
        if (active)
        {
            spdlog::shutdown();
            call(Command::Shutdown);
        }
    }
};
inline Bootstrap bootstrap;
} // namespace klog_detail

#define LOG_CRITICAL(log_format, ...) LOGGER_CRITICAL(klog_detail::logTarget(), log_format, ##__VA_ARGS__)
#define LOG_ERROR(log_format, ...) LOGGER_ERROR(klog_detail::logTarget(), log_format, ##__VA_ARGS__)
#define LOG_WARN(log_format, ...) LOGGER_WARN(klog_detail::logTarget(), log_format, ##__VA_ARGS__)
#define LOG_INFO(log_format, ...) LOGGER_INFO(klog_detail::logTarget(), log_format, ##__VA_ARGS__)
#define LOG_SUCCESS(log_format, ...) LOGGER_SUCCESS(klog_detail::logTarget(), log_format, ##__VA_ARGS__)
#define LOG_DEBUG(log_format, ...) LOGGER_DEBUG(klog_detail::logTarget(), log_format, ##__VA_ARGS__)
#define LOG_TRACE(log_format, ...) LOGGER_TRACE(klog_detail::logTarget(), log_format, ##__VA_ARGS__)
#define LOG_TEMP(log_format, ...)                                                                                 \
    LOGGER_INFO(klog_detail::logTarget(), (std::string("[temp] ") + log_format), ##__VA_ARGS__)

// #define GUI_FORMAT(log_format, qt_format) std::string(log_format).append(qt_format).c_str()

#define LOG_GUI_CLICK(widget)                                                                                     \
    LOG_INFO("[GUI_CLICK] button name:{}, text:{}", widget->objectName().toLocal8Bit().data(),                    \
             widget->text().toLocal8Bit().data())
#define LOG_GUI_INPUT(widget)                                                                                     \
    LOG_INFO("[GUI_INPUT] edit name:{}, text:{}", widget->objectName().toLocal8Bit().data(),                      \
             widget->text().toLocal8Bit().data())
#define LOG_GUI_POPUP(widget)                                                                                     \
    LOG_INFO("[GUI_POPUP] widget or dialog name:{}", widget->objectName().toLocal8Bit().data())

/** \brief 进程日志门面。仅支持在正常业务线程中调用，禁止在 DLL 入口或其静态构造、析构中调用。 */
class KSpdlog
{
    using Cmd = klog_detail::Command;

  public:
#ifdef _WIN32
    /// \brief 只有调用方刚创建的独立控制台允许修改字体和输出代码页。
    enum class ConsoleMode { Existing, NewlyAllocated };

    /** \brief 绑定当前屏幕缓冲区，保留重定向的标准流。
     *  \param mode 默认保留现有终端设置。AllocConsole 成功后可指定 NewlyAllocated。
     *  \return 绑定成功返回零，失败返回 Win32 错误码。字体设置失败仅记录警告。
     */
    static DWORD BindConsole(ConsoleMode mode = ConsoleMode::Existing)
    {
        const auto result = klog_detail::call(mode == ConsoleMode::NewlyAllocated ? Cmd::BindNewConsole
                                                                                : Cmd::BindConsole);
        return result < 0 ? ERROR_GEN_FAILURE : static_cast<DWORD>(result);
    }
#endif
    /** \brief 主动切换根目录。成功后仅尝试清理当前实例上一代目录，失败保留旧输出。
     * \param root_log_dir UTF-8 根目录。首次请求若为本函数则直接采用该目录。
     * \param log_level 进程共享的日志等级。
     * \param is_async 是否使用进程异步队列。
     * \return 本模块转发器，失败为空。不得跨 DLL 传递或在模块卸载后持有。
     */
    static std::shared_ptr<spdlog::logger> InitLog(const std::string &root_log_dir,
                                                   spdlog::level::level_enum log_level, bool is_async = true)
    {
        return klog_detail::call(Cmd::Reset, root_log_dir, log_level, is_async) == 0 ? klog_detail::proxy()
                                                                                     : nullptr;
    }
    /// \brief 创建当前实例的子目录并切换输出，保留之前的文件。只接受单个目录名。
    static std::shared_ptr<spdlog::logger> SwitchLogFile(const std::string &name)
    {
        return klog_detail::call(Cmd::Switch, name) == 0 ? klog_detail::proxy() : nullptr;
    }
    /// \brief 等待此前排队的日志写入并刷新，不注销任何日志器。
    static void FlushLog() { klog_detail::call(Cmd::Flush); }
    /// \brief 仅在进程结束前、其他生产者停止后调用。DLL 卸载不得关闭进程日志。
    static void Shutdown() { klog_detail::call(Cmd::Shutdown); }
    /// \brief 查询当前运行实例的根目录、实例目录、子目录及实际日志文件，返回 UTF-8 路径。
    static std::string GetLogRootDir() { return klog_detail::query(Cmd::Root); }
    static std::string GetInstanceLogDir() { return klog_detail::query(Cmd::Instance); }
    static std::string GetCurrentLogDir() { return klog_detail::query(Cmd::Current); }
    /// \brief 返回调用模块自身的日志路径。尚未写日志时打开该模块的文件。
    static std::string GetCurrentLogFile() { return klog_detail::query(Cmd::File, klog_detail::callerId()); }
    static std::string GetInstanceId() { return klog_detail::query(Cmd::Id); }
    static unsigned long GetProcessId() { return klog_detail::pid(); }
    /// \brief 进程运行时只建一次，主动 Reset 只增加代次。
    static int64_t GetInitCount() { return klog_detail::call(Cmd::Count); }
    /// \brief 当前目录代次，从 1 开始，SwitchLogFile 不增加代次。
    static int64_t GetGeneration() { return klog_detail::call(Cmd::Generation); }
    /// \brief 查询是否已创建运行实例，不创建默认目录。
    static bool IsInitialized() { return klog_detail::call(Cmd::Count) == 1; }
    /// \brief 设置同一进程内所有 KLog 模块共享的输出等级。
    static void SetLogLevel(spdlog::level::level_enum level) { klog_detail::call(Cmd::SetLevel, "", level); }
    /// \brief 保留调用方自建输出通道使用的文件头回调。
    static void WriteLogHeader(const std::string &loggername, const spdlog::filename_t &filename,
                               std::FILE *file_stream, const std::string &log_pattern);
};
inline void KSpdlog::WriteLogHeader(const string &loggername, const filename_t &filename, std::FILE *file_stream,
                                    const string &log_pattern)
{
    char head_buf[1000] = {0};
    std::snprintf(head_buf, sizeof(head_buf), "log header:logger name:%s log filename:%s log pattern:%s\n",
                  loggername.c_str(), localtoutf8(filename).c_str(), log_pattern.c_str());
    fputs(head_buf, file_stream);
    fflush(file_stream);
}
