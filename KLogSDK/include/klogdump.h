/*****************************************************************//**
 * \file klogdump.h
 * \brief 崩溃转储接口，按需加载系统 DbgHelp。
 * \author jiangke
 * \date December 2026
 ***********************************************************************/
#pragma once
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <DbgHelp.h>
#endif

#include <string>
#include <memory>
#include <atomic>
#include <mutex>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#ifndef _WIN32
#include "posixcrashhandler.h"
#endif
namespace klog_detail
{
#ifdef _WIN32
class KLogDump
{
  public:
    static KLogDump &instance()
    {
        static KLogDump _instance;
        return _instance;
    }

    /**
     * \brief 注册未处理异常回调，异常发生时写入同名的 .dmp 和 .stack 文件。
     * \param dumpFilePath 已存在且可写的输出目录。
     * \return 0 表示完成注册。文件在异常发生后生成。
     */
    static int Generate(const std::string &dumpFilePath)
    {
        const std::string stamp = LocalTimeStamp();
        auto next = std::make_shared<const Paths>(Paths{
            std::filesystem::u8path(dumpFilePath + "/dump_" + stamp + ".dmp"),
            std::filesystem::u8path(dumpFilePath + "/dump_" + stamp + ".stack")});
#if defined(__cpp_lib_atomic_shared_ptr)
        PathsForCrash().store(next);
#else
        std::atomic_store(&PathsForCrash(), next);
#endif
        static std::once_flag registered;
        std::call_once(registered, [] { SetUnhandledExceptionFilter(KLogDump::UnhandledExceptionHandler); });
        return 0;
    }

  private:
    /// 本地时间戳 "YYYYMMDD-HHMMSS"，标准库实现（替代 GetLocalTime）
    static std::string LocalTimeStamp()
    {
        std::time_t t = std::time(nullptr);
        std::tm tm_buf{};
#ifdef _WIN32
        localtime_s(&tm_buf, &t);
#else
        localtime_r(&t, &tm_buf);
#endif
        char buf[32] = {0};
        std::strftime(buf, sizeof(buf), "%Y%m%d-%H%M%S", &tm_buf);
        return buf;
    }

    // 崩溃时依次：1.写 dmp 文件  2.写调用栈文件
    static LONG WINAPI UnhandledExceptionHandler(EXCEPTION_POINTERS *exceptionInfo)
    {
        if (IsDebuggerPresent())
        {
            return EXCEPTION_CONTINUE_SEARCH;
        }

#if defined(__cpp_lib_atomic_shared_ptr)
        const auto paths = PathsForCrash().load();
#else
        const auto paths = std::atomic_load(&PathsForCrash());
#endif
        if (!paths)
            return EXCEPTION_CONTINUE_SEARCH;
        GenerateMiniDump(exceptionInfo, paths->dump);

        std::ofstream logFile(paths->stack, std::ios::app);
        if (logFile.is_open())
        {
            logFile << "Exception code: 0x" << std::hex
                    << (exceptionInfo && exceptionInfo->ExceptionRecord
                            ? exceptionInfo->ExceptionRecord->ExceptionCode
                            : 0)
                    << std::dec << "\n";
            WriteStackTrace(logFile, exceptionInfo ? exceptionInfo->ContextRecord : NULL);
            logFile.close();
        }

        return EXCEPTION_EXECUTE_HANDLER;
    }

    static int GenerateMiniDump(PEXCEPTION_POINTERS pExceptionPointers, const std::filesystem::path& dump)
    {
        // 定义函数指针
        typedef BOOL(WINAPI *
                     MiniDumpWriteDumpT)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                         PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
        // 从 "DbgHelp.dll" 库中获取 "MiniDumpWriteDump" 函数
        MiniDumpWriteDumpT pfnMiniDumpWriteDump = NULL;
        HMODULE hDbgHelp = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (NULL == hDbgHelp)
        {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        pfnMiniDumpWriteDump = (MiniDumpWriteDumpT)GetProcAddress(hDbgHelp, "MiniDumpWriteDump");

        if (NULL == pfnMiniDumpWriteDump)
        {
            FreeLibrary(hDbgHelp);
            return EXCEPTION_CONTINUE_SEARCH;
        }
        // 创建 dmp 文件件
        HANDLE hDumpFile = CreateFileW(dump.c_str(), GENERIC_READ | GENERIC_WRITE,
                                       FILE_SHARE_WRITE | FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
        if (INVALID_HANDLE_VALUE == hDumpFile)
        {
            FreeLibrary(hDbgHelp);
            return EXCEPTION_CONTINUE_SEARCH;
        }
        // 写入 dmp 文件
        MINIDUMP_EXCEPTION_INFORMATION expParam;
        expParam.ThreadId = GetCurrentThreadId();
        expParam.ExceptionPointers = pExceptionPointers;
        expParam.ClientPointers = FALSE;
        pfnMiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hDumpFile, MiniDumpWithDataSegs,
                             (pExceptionPointers ? &expParam : NULL), NULL, NULL);
        // 释放文件
        CloseHandle(hDumpFile);
        FreeLibrary(hDbgHelp);
        return EXCEPTION_EXECUTE_HANDLER;
    }

    static void WriteStackTrace(std::ofstream &logFile, PCONTEXT contextRecord)
    {
        DWORD64 stack[100];
        unsigned int frames = 0;
        SYMBOL_INFO *symbol;
        HANDLE process;
        IMAGEHLP_LINE64 line;
        DWORD displacement;

        // 和 MiniDumpWriteDump 一样，在运行时解析符号，不要求调用方链接 DbgHelp.lib。
        struct Module
        {
            HMODULE handle = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            ~Module()
            {
                if (handle)
                    FreeLibrary(handle);
            }
        } module;
        if (!module.handle)
            return;
        auto pSymInitialize =
            reinterpret_cast<decltype(&::SymInitialize)>(GetProcAddress(module.handle, "SymInitialize"));
        auto pSymCleanup =
            reinterpret_cast<decltype(&::SymCleanup)>(GetProcAddress(module.handle, "SymCleanup"));
        auto pSymFunctionTableAccess64 = reinterpret_cast<decltype(&::SymFunctionTableAccess64)>(
            GetProcAddress(module.handle, "SymFunctionTableAccess64"));
        auto pSymGetModuleBase64 = reinterpret_cast<decltype(&::SymGetModuleBase64)>(
            GetProcAddress(module.handle, "SymGetModuleBase64"));
        auto pStackWalk64 =
            reinterpret_cast<decltype(&::StackWalk64)>(GetProcAddress(module.handle, "StackWalk64"));
        auto pSymFromAddr =
            reinterpret_cast<decltype(&::SymFromAddr)>(GetProcAddress(module.handle, "SymFromAddr"));
        auto pSymGetLineFromAddr64 = reinterpret_cast<decltype(&::SymGetLineFromAddr64)>(
            GetProcAddress(module.handle, "SymGetLineFromAddr64"));
        if (!pSymInitialize || !pSymCleanup || !pSymFunctionTableAccess64 || !pSymGetModuleBase64 ||
            !pStackWalk64 || !pSymFromAddr || !pSymGetLineFromAddr64)
            return;
        process = GetCurrentProcess();
        if (!pSymInitialize(process, NULL, TRUE))
            return;

        if (contextRecord != NULL)
        {
            // pStackWalk64 会修改 CONTEXT，使用副本
            CONTEXT context = *contextRecord;
            STACKFRAME64 frame;
            memset(&frame, 0, sizeof(frame));
            DWORD machineType;
#if defined(_M_IX86)
            machineType = IMAGE_FILE_MACHINE_I386;
            frame.AddrPC.Offset = context.Eip;
            frame.AddrFrame.Offset = context.Ebp;
            frame.AddrStack.Offset = context.Esp;
#elif defined(_M_X64)
            machineType = IMAGE_FILE_MACHINE_AMD64;
            frame.AddrPC.Offset = context.Rip;
            frame.AddrFrame.Offset = context.Rbp;
            frame.AddrStack.Offset = context.Rsp;
#elif defined(_M_ARM64)
            machineType = IMAGE_FILE_MACHINE_ARM64;
            frame.AddrPC.Offset = context.Pc;
            frame.AddrFrame.Offset = context.Fp;
            frame.AddrStack.Offset = context.Sp;
#else
#error "Unsupported platform"
#endif
            frame.AddrPC.Mode = AddrModeFlat;
            frame.AddrFrame.Mode = AddrModeFlat;
            frame.AddrStack.Mode = AddrModeFlat;

            HANDLE thread = GetCurrentThread();
            while (frames < 100 && pStackWalk64(machineType, process, thread, &frame, &context, NULL,
                                                pSymFunctionTableAccess64, pSymGetModuleBase64, NULL))
            {
                if (frame.AddrPC.Offset == 0)
                {
                    break;
                }
                stack[frames++] = frame.AddrPC.Offset;
            }
        }
        else
        {
            void *rawStack[100];
            USHORT count = CaptureStackBackTrace(0, 100, rawStack, NULL);
            for (USHORT i = 0; i < count; i++)
            {
                stack[frames++] = (DWORD64)(rawStack[i]);
            }
        }
        symbol = (SYMBOL_INFO *)calloc(sizeof(SYMBOL_INFO) + 256 * sizeof(char), 1);
        if (symbol == NULL)
        {
            pSymCleanup(process);
            return;
        }
        symbol->MaxNameLen = 255;
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);

        line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);

        for (unsigned int i = 0; i < frames; i++)
        {
            if (pSymFromAddr(process, stack[i], 0, symbol))
            {
                logFile << symbol->Name << " - 0x" << std::hex << symbol->Address << std::dec;
            }
            else
            {
                logFile << "<unknown> - 0x" << std::hex << stack[i] << std::dec;
            }

            if (pSymGetLineFromAddr64(process, stack[i], &displacement, &line))
            {
                logFile << " at " << line.FileName << ":" << line.LineNumber;
            }

            logFile << "\n";
        }

        free(symbol);
        pSymCleanup(process);
    }

  private:
    /// 每一代路径作为整体发布，避免一次异常使用两代不同的文件名。
    struct Paths { std::filesystem::path dump, stack; };
#if defined(__cpp_lib_atomic_shared_ptr)
    using PublishedPaths = std::atomic<std::shared_ptr<const Paths>>;
#else
    using PublishedPaths = std::shared_ptr<const Paths>;
#endif
    static PublishedPaths& PathsForCrash()
    {
        static PublishedPaths paths;
        return paths;
    }
};
#else  // !_WIN32
// POSIX 实现：MiniDump 是 Windows 专有格式，这里捕获致命信号，
// 把信号号和调用栈写入 dump_YYYYMMDD-HHMMSS.stack，再按默认行为退出（可同时产生 core dump）。
class KLogDump
{
  public:
    static KLogDump &instance()
    {
        static KLogDump _instance;
        return _instance;
    }
    /// \brief POSIX 平台注册信号处理器，异常时写入 .stack 文件。
    static int Generate(const std::string &dumpFilePath)
    {
        kk_posix_crash::Install(dumpFilePath + "/dump_" + kk_posix_crash::LocalTimeStamp() + ".stack");
        return 0;
    }
};
#endif // _WIN32
} // namespace klog_detail

/// 公开转储类名，内部实现仍位于日志命名空间。
using KLogDump = klog_detail::KLogDump;
