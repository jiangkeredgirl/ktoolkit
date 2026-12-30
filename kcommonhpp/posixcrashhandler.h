/*********************************************************************
 * \file   posixcrashhandler.h
 * \brief  非 Windows 平台的崩溃信息记录（GenerateDumpInfo 的 POSIX 实现）
 *
 *         捕获 SIGSEGV/SIGABRT/SIGFPE/SIGILL/SIGBUS，把信号号和调用栈
 *         写入指定文件，然后恢复默认处理并重新抛出信号，
 *         使进程按原方式终止（若开启了 core dump 仍会生成 core 文件）。
 *
 *         信号处理函数内只使用 async-signal-safe 的调用：
 *         open/write/close/backtrace_symbols_fd/signal/raise。
 *         backtrace() 首次调用可能分配内存，因此在 Install() 中预热。
 *
 *         本文件在 kcommonhpp 与 KLogSDK/include 中各有一份相同副本，
 *         两个目录分别独立发布，修改时请保持同步。
 *********************************************************************/
#pragma once

#ifndef _WIN32

#include <csignal>
#include <cstring>
#include <ctime>
#include <string>
#include <fcntl.h>
#include <unistd.h>

#if defined(__has_include)
#if __has_include(<execinfo.h>)
#include <execinfo.h>
#define KK_HAS_EXECINFO 1
#endif
#endif

namespace kk_posix_crash
{
    /// 本地时间戳 "YYYYMMDD-HHMMSS"
    inline std::string LocalTimeStamp()
    {
        std::time_t t = std::time(nullptr);
        std::tm tm_buf{};
        localtime_r(&t, &tm_buf);
        char buf[32] = { 0 };
        std::strftime(buf, sizeof(buf), "%Y%m%d-%H%M%S", &tm_buf);
        return buf;
    }

    /// 信号处理函数中不能构造 std::string，路径预先存入固定缓冲区
    inline char* StackFilePath()
    {
        static char path[4096] = { 0 };
        return path;
    }

    inline void WriteStr(int fd, const char* s)
    {
        ssize_t r = ::write(fd, s, std::strlen(s));
        (void)r;
    }

    inline void WriteInt(int fd, int v)
    {
        char buf[16];
        int i = sizeof(buf);
        bool neg = v < 0;
        unsigned int u = neg ? static_cast<unsigned int>(-v) : static_cast<unsigned int>(v);
        do
        {
            buf[--i] = static_cast<char>('0' + u % 10);
            u /= 10;
        } while (u != 0 && i > 1);
        if (neg)
        {
            buf[--i] = '-';
        }
        ssize_t r = ::write(fd, buf + i, sizeof(buf) - i);
        (void)r;
    }

    inline void SignalHandler(int sig)
    {
        int fd = ::open(StackFilePath(), O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd >= 0)
        {
            WriteStr(fd, "Signal: ");
            WriteInt(fd, sig);
            WriteStr(fd, "\n");
#ifdef KK_HAS_EXECINFO
            void* frames[100];
            int count = ::backtrace(frames, 100);
            ::backtrace_symbols_fd(frames, count, fd);
#else
            WriteStr(fd, "<backtrace not available on this platform>\n");
#endif
            ::close(fd);
        }
        // 恢复默认处理并重新抛出，保持原有的终止行为
        std::signal(sig, SIG_DFL);
        std::raise(sig);
    }

    /// 安装崩溃处理，stack_file 为崩溃时写入调用栈的文件路径
    inline void Install(const std::string& stack_file)
    {
        std::strncpy(StackFilePath(), stack_file.c_str(), 4095);
        StackFilePath()[4095] = '\0';
#ifdef KK_HAS_EXECINFO
        // 预热：backtrace 首次调用会加载 libgcc，可能 malloc，不能留到信号处理函数里
        void* dummy[1];
        ::backtrace(dummy, 1);
#endif
        for (int sig : { SIGSEGV, SIGABRT, SIGFPE, SIGILL, SIGBUS })
        {
            std::signal(sig, SignalHandler);
        }
    }
}

#endif // !_WIN32
