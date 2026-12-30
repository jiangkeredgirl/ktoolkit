/*****************************************************************//**
 * \file spdlogwrapper.h
 * \brief spdlog 输出通道、日志宏、创建和释放函数。
 * \author jiangke
 * \date December 2026
 ***********************************************************************/
#pragma once
#include <map>
#include "spdlog/spdlog.h"
#include "spdlog/sinks/stdout_color_sinks.h"
#include "spdlog/sinks/basic_file_sink.h"
#include "spdlog/sinks/daily_file_sink.h"
#include "spdlog/sinks/hourly_file_sink.h"
#include "spdlog/sinks/rotating_file_sink.h"
#include "spdlog/async.h"
#include "spdlog/pattern_formatter.h"
#include "spdlog/sinks/stdout_sinks.h"
#include "spdlog/common.h"
#include <spdlog/fmt/fmt.h>
using namespace spdlog;

#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <spdlog/fwd.h>
#include "../../kcommonhpp/codeformat.h"

#define SIZE_100M (1024 * 1024 * 100)
#define FILES_NUM 1000
#ifdef _WIN32
#define __FILENAME__ (strrchr(__FILE__, '\\') ? (strrchr(__FILE__, '\\') + 1) : __FILE__)
#else
#define __FILENAME__ (strrchr(__FILE__, '/') ? (strrchr(__FILE__, '/') + 1) : __FILE__)
#endif

namespace klog_detail
{
/// \brief 放在源码位置之前，普通 LOG_INFO 的消息正文不会被识别为成功标记。
inline constexpr char successPrefix[] = "[SUCCESS] ";
inline bool isSuccess(spdlog::string_view_t payload)
{
    constexpr auto size = sizeof(successPrefix) - 1;
    return payload.size() >= size && std::memcmp(payload.data(), successPrefix, size) == 0;
}

/** \brief 两个通道分别持有固定配色，并发输出时无需反复修改 INFO 的颜色。 */
class ColorConsole final : public spdlog::sinks::stdout_color_sink_mt
{
    using Base = spdlog::sinks::stdout_color_sink_mt;
    Base success;

  public:
    ColorConsole()
    {
#ifdef _WIN32
        set_color(spdlog::level::info, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
        success.set_color(spdlog::level::info, FOREGROUND_GREEN);
#else
        set_color(spdlog::level::info, "\033[97m");
        success.set_color(spdlog::level::info, success.green);
#endif
    }
    void log(const spdlog::details::log_msg &msg) override
    {
        if (msg.level == spdlog::level::info && isSuccess(msg.payload))
            success.log(msg);
        else
            Base::log(msg);
    }
    void set_formatter(std::unique_ptr<spdlog::formatter> formatter) override
    {
        success.set_formatter(formatter->clone());
        Base::set_formatter(std::move(formatter));
    }
    void set_pattern(const std::string &pattern) override
    {
        success.set_pattern(pattern);
        Base::set_pattern(pattern);
    }
};

inline std::shared_ptr<spdlog::logger> findLogger(const std::string &name);
inline void write(spdlog::logger &logger, spdlog::level::level_enum level, fmt::string_view pattern,
           fmt::format_args args);

/// 在调用表达式内构造参数视图，保留原始 fmt 格式化类型。
template <class... Args>
inline void message(spdlog::logger &logger, spdlog::level::level_enum level, fmt::string_view pattern, Args &&...args)
{
    write(logger, level, pattern, fmt::make_format_args(args...));
}
}

#define KLOG_WRITE(target, severity, ...)                                                                      \
    do                                                                                                         \
    {                                                                                                          \
        if (auto &&klog_target_ = (target))                                                                    \
            klog_detail::message(*klog_target_, spdlog::level::severity, __VA_ARGS__);                         \
    } while (false)
#define KLOG_LOCATION(pattern)                                                                                 \
    (std::string("[") + __FILENAME__ + ":" + __FUNCTION__ + "()#" + std::to_string(__LINE__) + "] " + (pattern))
#define logsuffix(pattern) fmt::runtime(KLOG_LOCATION(pattern))
#define LOGGER_CRITICAL(target, pattern, ...) KLOG_WRITE(target, critical, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGER_ERROR(target, pattern, ...) KLOG_WRITE(target, err, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGER_WARN(target, pattern, ...) KLOG_WRITE(target, warn, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGER_INFO(target, pattern, ...) KLOG_WRITE(target, info, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGER_SUCCESS(target, pattern, ...)                                                                   \
    KLOG_WRITE(target, info, klog_detail::successPrefix + KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGER_DEBUG(target, pattern, ...) KLOG_WRITE(target, debug, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGER_TRACE(target, pattern, ...) KLOG_WRITE(target, trace, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGER_DATA(target, pattern, ...) KLOG_WRITE(target, info, pattern, ##__VA_ARGS__)

#define LOGGERNAME_CRITICAL(target, pattern, ...)                                                              \
    KLOG_WRITE(klog_detail::findLogger(target), critical, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGERNAME_ERROR(target, pattern, ...)                                                                 \
    KLOG_WRITE(klog_detail::findLogger(target), err, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGERNAME_WARN(target, pattern, ...)                                                                  \
    KLOG_WRITE(klog_detail::findLogger(target), warn, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGERNAME_INFO(target, pattern, ...)                                                                  \
    KLOG_WRITE(klog_detail::findLogger(target), info, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGERNAME_SUCCESS(target, pattern, ...)                                                               \
    LOGGER_SUCCESS(klog_detail::findLogger(target), pattern, ##__VA_ARGS__)
#define LOGGERNAME_DEBUG(target, pattern, ...)                                                                 \
    KLOG_WRITE(klog_detail::findLogger(target), debug, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGERNAME_TRACE(target, pattern, ...)                                                                 \
    KLOG_WRITE(klog_detail::findLogger(target), trace, KLOG_LOCATION(pattern), ##__VA_ARGS__)
#define LOGGERNAME_DATA(target, pattern, ...)                                                                  \
    KLOG_WRITE(klog_detail::findLogger(target), info, pattern, ##__VA_ARGS__)

inline const std::string g_spdlog_default_pattern("%^[%n][%6t][%8l][%Y-%m-%d %H:%M:%S.%e][%s:%!:%#] %v%$");
using after_open_eventf = std::function<void(const spdlog::filename_t &, std::FILE *)>;

inline int SpdlogInit(const std::string &log_pattern);
inline std::shared_ptr<spdlog::logger> CreateLogger(const std::string &logger_name, bool is_stdout, bool is_fileout,
                                             bool is_async, bool is_daily, bool is_rotate,
                                             const std::string &file_path,
                                             spdlog::level::level_enum log_level = spdlog::level::info,
                                             const std::string &_log_pattern = g_spdlog_default_pattern,
                                             after_open_eventf open_eventf = nullptr);
inline std::shared_ptr<spdlog::logger> CreateLoggerWithSplitFileByLogLevel(
    const std::string &logger_name, bool is_stdout, bool is_fileout, bool is_async, bool is_daily,
    bool is_rotate, const std::string &file_path, spdlog::level::level_enum log_level = spdlog::level::info,
    const std::string &_log_pattern = g_spdlog_default_pattern);
inline void DropLog();

namespace klog_detail
{
/// 根据名称获取现有日志对象，调用期间由 shared_ptr 保持其存活。
inline std::shared_ptr<spdlog::logger> findLogger(const std::string &name)
{
    return spdlog::get(name);
}

/// 在调用线程内完成格式化，避免将借用的参数跨线程传递。
inline void write(spdlog::logger &logger, spdlog::level::level_enum level, fmt::string_view pattern,
           fmt::format_args args)
{
    if (logger.should_log(level))
    {
        try
        {
            logger.log(level, fmt::vformat(pattern, args));
        }
        catch (const fmt::format_error &error)
        {
            // 格式串来自调用方，错误不能中断业务线程。
            logger.log(level, "log format error: {}", error.what());
        }
    }
}
}

inline int SpdlogInit(const string &log_pattern)
{
    spdlog::init_thread_pool(819200, 1);
    // 当遇到错误级别以上的立刻刷新到日志
    spdlog::flush_on(spdlog::level::err);
    // 每三秒刷新一次
    //  periodically flush all *registered* loggers every 3 seconds:
    //  warning: only use if all your loggers are thread safe ("_mt" loggers)
    spdlog::flush_every(std::chrono::seconds(3));
    // 在模式中包含 %t 来输出线程ID
    // spdlog::set_pattern("[%Y-%m-%d %H:%M:%S] [%l] [thread %t] %v");
    spdlog::set_pattern(log_pattern);

    return 0;
}

inline std::shared_ptr<spdlog::logger> CreateLogger(const string &logger_name, bool is_stdout, bool is_fileout,
                                             bool is_async, bool is_daily, bool is_rotate,
                                             const string &file_path, spdlog::level::level_enum log_level,
                                             const string &_log_pattern, after_open_eventf open_eventf)
{

    // 当遇到错误级别以上的立刻刷新到日志
    // spdlog::flush_on(spdlog::level::err);
    // 每三秒刷新一次
    //  periodically flush all *registered* loggers every 3 seconds:
    //  warning: only use if all your loggers are thread safe ("_mt" loggers)
    // spdlog::flush_every(std::chrono::seconds(3));

    // 假设 logger 名字叫 "file_logger"
    spdlog::drop(logger_name); // 只替换指定的命名日志器

    std::shared_ptr<spdlog::logger> logger = nullptr;

    // spdlog::init_thread_pool(819200, 1);

    string log_pattern(_log_pattern);
    if (log_pattern.empty())
    {
        log_pattern = g_spdlog_default_pattern;
    }

    if (is_async)
    {
        std::vector<spdlog::sink_ptr> sinks;
        logger =
            std::make_shared<spdlog::async_logger>(logger_name, sinks.begin(), sinks.end(),
                                                   spdlog::thread_pool(), spdlog::async_overflow_policy::block);
    }
    else
    {
        logger = std::make_shared<spdlog::logger>(logger_name);
    }
    logger->set_level(log_level);
    logger->set_pattern(log_pattern);
    spdlog::register_logger(logger);

    if (is_stdout)
    {
        auto stdout_sink = std::make_shared<klog_detail::ColorConsole>();
        stdout_sink->set_level(spdlog::level::info);
        logger->sinks().push_back(stdout_sink);
    }

    if (is_fileout)
    {
        std::shared_ptr<spdlog::sinks::sink> sink = nullptr;
        if (is_daily)
        {
            if (open_eventf)
            {
                spdlog::file_event_handlers handlers;
                handlers.after_open = open_eventf;
                auto daily_sink =
                    std::make_shared<spdlog::sinks::daily_file_sink_mt>(file_path, 0, 0, false, 0, handlers);
                sink = daily_sink;
            }
            else
            {
                auto daily_sink = std::make_shared<spdlog::sinks::daily_file_sink_mt>(file_path, 0, 0);
                sink = daily_sink;
            }
        }
        else if (is_rotate)
        {
            auto rotate_sink =
                std::make_shared<spdlog::sinks::rotating_file_sink_mt>(file_path, SIZE_100M, FILES_NUM);
            sink = rotate_sink;
        }
        else
        {
            auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(file_path, true);
            sink = file_sink;
        }
        logger->sinks().push_back(sink);
    }
    logger->set_level(log_level);
    logger->set_pattern(log_pattern);
    logger->info("CreateLogger()  logger created logger name:{}, log file path:{}", logger_name,
                 localtoutf8(file_path));
    logger->info("CreateLogger()  logger创建成功, 名字:{}, 名字长度:{}", logger_name, logger_name.size());
    return logger;
}

inline std::shared_ptr<spdlog::logger> CreateLoggerWithSplitFileByLogLevel(
    const string &logger_name, bool is_stdout, bool is_fileout, bool is_async, bool is_daily, bool is_rotate,
    const string &file_path, spdlog::level::level_enum log_level, const string &_log_pattern)
{
    std::shared_ptr<spdlog::logger> logger = nullptr;

    string log_pattern(_log_pattern);
    if (log_pattern.empty())
    {
        log_pattern = g_spdlog_default_pattern;
    }

    if (is_async)
    {
        spdlog::init_thread_pool(8192, 1);
        std::vector<spdlog::sink_ptr> sinks;
        logger =
            std::make_shared<spdlog::async_logger>(logger_name, sinks.begin(), sinks.end(),
                                                   spdlog::thread_pool(), spdlog::async_overflow_policy::block);
    }
    else
    {
        logger = std::make_shared<spdlog::logger>(logger_name);
    }
    logger->set_level(log_level);
    logger->set_pattern(log_pattern);
    spdlog::register_logger(logger);

    if (is_stdout)
    {
        auto stdout_sink = std::make_shared<klog_detail::ColorConsole>();
        stdout_sink->set_level(spdlog::level::info);
        logger->sinks().push_back(stdout_sink);
    }

    if (is_fileout)
    {
        string base_file_path = file_path;
        string suffix;
        string::size_type dot_pos = base_file_path.rfind(".");
        if (dot_pos != string::npos)
        {
            base_file_path = base_file_path.erase(dot_pos, base_file_path.size() - dot_pos);
            suffix = base_file_path.substr(dot_pos);
        }

        string critical_file_path = base_file_path + "_critical" + suffix;
        string error_file_path = base_file_path + "_error" + suffix;
        string warn_file_path = base_file_path + "_warn" + suffix;
        string info_file_path = base_file_path + "_info" + suffix;
        string debug_file_path = base_file_path + "_debug" + suffix;
        string trace_file_path = base_file_path + "_trace" + suffix;
        map<int, string> log_level_file_paths;
        log_level_file_paths[spdlog::level::critical] = critical_file_path;
        log_level_file_paths[spdlog::level::err] = error_file_path;
        log_level_file_paths[spdlog::level::warn] = warn_file_path;
        log_level_file_paths[spdlog::level::info] = info_file_path;
        log_level_file_paths[spdlog::level::debug] = debug_file_path;
        log_level_file_paths[spdlog::level::trace] = trace_file_path;

        switch (log_level)
        {
        case spdlog::level::critical: {
            std::shared_ptr<spdlog::sinks::sink> sink = nullptr;
            if (is_daily)
            {
                auto daily_sink =
                    std::make_shared<spdlog::sinks::hourly_file_sink_mt>(log_level_file_paths[log_level], 0, 0);
                sink = daily_sink;
            }
            else if (is_rotate)
            {
                auto rotate_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                    log_level_file_paths[log_level], SIZE_100M, FILES_NUM);
                sink = rotate_sink;
            }
            else
            {
                auto file_sink =
                    std::make_shared<spdlog::sinks::basic_file_sink_mt>(log_level_file_paths[log_level], true);
                sink = file_sink;
            }
            sink->set_level(log_level);
            logger->sinks().push_back(sink);
        }

        case spdlog::level::err: {
            std::shared_ptr<spdlog::sinks::sink> sink = nullptr;
            if (is_daily)
            {
                auto daily_sink =
                    std::make_shared<spdlog::sinks::daily_file_sink_mt>(log_level_file_paths[log_level], 0, 0);
                sink = daily_sink;
            }
            else if (is_rotate)
            {
                auto rotate_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                    log_level_file_paths[log_level], SIZE_100M, FILES_NUM);
                sink = rotate_sink;
            }
            else
            {
                auto file_sink =
                    std::make_shared<spdlog::sinks::basic_file_sink_mt>(log_level_file_paths[log_level], true);
                sink = file_sink;
            }
            sink->set_level(log_level);
            logger->sinks().push_back(sink);
        }

        case spdlog::level::warn: {
            std::shared_ptr<spdlog::sinks::sink> sink = nullptr;
            if (is_daily)
            {
                auto daily_sink =
                    std::make_shared<spdlog::sinks::daily_file_sink_mt>(log_level_file_paths[log_level], 0, 0);
                sink = daily_sink;
            }
            else if (is_rotate)
            {
                auto rotate_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                    log_level_file_paths[log_level], SIZE_100M, FILES_NUM);
                sink = rotate_sink;
            }
            else
            {
                auto file_sink =
                    std::make_shared<spdlog::sinks::basic_file_sink_mt>(log_level_file_paths[log_level], true);
                sink = file_sink;
            }
            sink->set_level(log_level);
            logger->sinks().push_back(sink);
        }

        case spdlog::level::info: {
            std::shared_ptr<spdlog::sinks::sink> sink = nullptr;
            if (is_daily)
            {
                auto daily_sink =
                    std::make_shared<spdlog::sinks::daily_file_sink_mt>(log_level_file_paths[log_level], 0, 0);
                sink = daily_sink;
            }
            else if (is_rotate)
            {
                auto rotate_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                    log_level_file_paths[log_level], SIZE_100M, FILES_NUM);
                sink = rotate_sink;
            }
            else
            {
                auto file_sink =
                    std::make_shared<spdlog::sinks::basic_file_sink_mt>(log_level_file_paths[log_level], true);
                sink = file_sink;
            }
            sink->set_level(log_level);
            logger->sinks().push_back(sink);
        }

        case spdlog::level::debug: {
            std::shared_ptr<spdlog::sinks::sink> sink = nullptr;
            if (is_daily)
            {
                auto daily_sink =
                    std::make_shared<spdlog::sinks::daily_file_sink_mt>(log_level_file_paths[log_level], 0, 0);
                sink = daily_sink;
            }
            else if (is_rotate)
            {
                auto rotate_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                    log_level_file_paths[log_level], SIZE_100M, FILES_NUM);
                sink = rotate_sink;
            }
            else
            {
                auto file_sink =
                    std::make_shared<spdlog::sinks::basic_file_sink_mt>(log_level_file_paths[log_level], true);
                sink = file_sink;
            }
            sink->set_level(log_level);
            logger->sinks().push_back(sink);
        }

        case spdlog::level::trace: {
            std::shared_ptr<spdlog::sinks::sink> sink = nullptr;
            if (is_daily)
            {
                auto daily_sink =
                    std::make_shared<spdlog::sinks::daily_file_sink_mt>(log_level_file_paths[log_level], 0, 0);
                sink = daily_sink;
            }
            else if (is_rotate)
            {
                auto rotate_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                    log_level_file_paths[log_level], SIZE_100M, FILES_NUM);
                sink = rotate_sink;
            }
            else
            {
                auto file_sink =
                    std::make_shared<spdlog::sinks::basic_file_sink_mt>(log_level_file_paths[log_level], true);
                sink = file_sink;
            }
            sink->set_level(log_level);
            logger->sinks().push_back(sink);
        }
        break;
        default:
            break;
        }
    }

    logger->info("CreateLoggerWithSplitFileByLogLevel()  logger created logger name:{}, log file path:{}",
                 logger_name, localtoutf8(file_path));
    logger->info("CreateLoggerWithSplitFileByLogLevel()  logger创建成功, 名字:{}, 名字长度:{}", logger_name,
                 logger_name.size());
    return logger;
}

inline void DropLog()
{
    spdlog::drop_all();
}
