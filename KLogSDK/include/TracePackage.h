/*****************************************************************//**
 * \file TracePackage.h
 * \brief Trace 数据类型、动态库加载和日志接口。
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
#else
#include <dlfcn.h>
#endif
#include "traceprinter.h"
#include "traceloader.h"

#define KLOG_USE_DYNAMIC_DLL 1

#if KLOG_USE_DYNAMIC_DLL
#if !defined(_WIN32)
#define KLOG_DLL_NAME "libkloglib.so"
#elif defined(_WIN64)
#ifdef _DEBUG
#define KLOG_DLL_NAME "kloglib_x64_Debug.dll"
#else
#define KLOG_DLL_NAME "kloglib_x64_Release.dll"
#endif
#else
#ifdef _DEBUG
#define KLOG_DLL_NAME "kloglib_x32_Debug.dll"
#else
#define KLOG_DLL_NAME "kloglib_x32_Release.dll"
#endif
#endif
#endif

namespace KKTracePackage
{
class TraceLibrary
{
  private:
    TraceLibrary()
    {
        LoadTraceDll();
    }

  public:
    ~TraceLibrary()
    {
        FreeTraceDll();
    }

  public:
    static TraceLibrary *instance()
    {
        static TraceLibrary _instance;
        return &_instance;
    }

  private:
    /// 每个模块按需解析一次导出函数，缺少 DLL 时保持空指针。
    int LoadTraceDll();
    int FreeTraceDll();

  public:
    void *m_hDll = nullptr;
    kk::TracePrinterInstanceFun m_TracePrinterInstance = nullptr;
    kk::NewTraceLoaderFun m_NewTraceLoader = nullptr;
    kk::DeleteTraceLoaderFun m_DeleteTraceLoader = nullptr;
};

class TracePrinter
{
  private:
    TracePrinter()
    {
        if (TraceLibrary::instance()->m_TracePrinterInstance)
        {
            m_TracePrinter = TraceLibrary::instance()->m_TracePrinterInstance();
        }
    }

  public:
    static TracePrinter *instance()
    {
        static TracePrinter _instance;
        return &_instance;
    }
    template <typename... Args>
    int TraceOutLog(bool is_track, int level, const string &label, const string &module_name,
                    const string &file_name, const string &func_name, int line, const char *log_format,
                    Args... args)
    {
        if (m_TracePrinter)
        {
            m_TracePrinter->TraceOutLog(is_track, level, label, module_name, file_name, func_name, line,
                                        log_format, args...);
        }
        return 0;
    }

    virtual int WaitTraceThreadEnd()
    {
        if (m_TracePrinter)
        {
            m_TracePrinter->WaitTraceThreadEnd();
        }
        return 0;
    }

    virtual int CreateKlogConsole()
    {
        if (m_TracePrinter)
        {
            m_TracePrinter->CreateKlogConsole();
        }
        return 0;
    }

    virtual int SetKlogConsoleUTF8()
    {
        if (m_TracePrinter)
        {
            m_TracePrinter->SetKlogConsoleUTF8();
        }
        return 0;
    }

    virtual int GenerateDumpInfo()
    {
        if (m_TracePrinter)
        {
            m_TracePrinter->GenerateDumpInfo();
        }
        return 0;
    }

  public:
    static string GetModuleName()
    {
        return kk::TracePrinter::GetModuleName();
    }

  public:
    static string GetFileName(const string &path_name)
    {
        string file_name(path_name);
        string::size_type pos = file_name.find_last_of("\\/");
        if (pos != string::npos)
        {
            file_name = file_name.substr(pos + 1);
        }
        return file_name;
    }

  private:
    kk::TracePrinter *m_TracePrinter = nullptr;
};

class TraceLoader
{
  public:
    template <typename... Args>
    TraceLoader(bool is_track, int level, const string &label, const string &module_name,
                const string &file_name, const string &func_name, int line, const char *log_format,
                Args... args)
    {
        if (TraceLibrary::instance()->m_NewTraceLoader)
        {
            m_TraceLoader = TraceLibrary::instance()->m_NewTraceLoader(
                is_track, level, label, module_name, file_name, func_name, line, log_format, args...);
        }
    }
    ~TraceLoader()
    {
        if (m_TraceLoader)
        {
            if (TraceLibrary::instance()->m_DeleteTraceLoader)
            {
                TraceLibrary::instance()->m_DeleteTraceLoader(m_TraceLoader);
            }

            m_TraceLoader = nullptr;
        }
    }
    stringstream &trace_stream()
    {
        static thread_local stringstream ss;
        if (m_TraceLoader)
        {
            return m_TraceLoader->trace_stream();
        }
        ss.clear();
        ss.str("");
        return ss;
    }

  private:
    kk::TraceLoader *m_TraceLoader = nullptr;
};
}

/// 从当前模块的地址定位模块名，保留原有 DLL 日志归属。
inline std::string kk::TracePrinter::GetModuleName()
{
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION mbi{};
    if (!::VirtualQuery(reinterpret_cast<const void *>(&GetModuleName), &mbi, sizeof(mbi)))
        return {};
    char module_name[MAX_PATH] = {0};
    const auto size = GetModuleFileNameA(static_cast<HMODULE>(mbi.AllocationBase), module_name, MAX_PATH);
    return GetFileName(std::string(module_name, size));
#else
    Dl_info info{};
    if (dladdr(reinterpret_cast<void *>(&TracePrinter::GetModuleName), &info) && info.dli_fname)
    {
        return GetFileName(info.dli_fname);
    }
    return string();
#endif
}

/// 仅成功解析全部接口时保留模块，避免使用已卸载代码的地址。
inline int KKTracePackage::TraceLibrary::LoadTraceDll()
{
    if (m_hDll)
        return 1;
#ifdef _WIN32
    m_hDll = ::LoadLibraryA(KLOG_DLL_NAME);
    auto resolve = [this](const char *name) { return ::GetProcAddress(static_cast<HMODULE>(m_hDll), name); };
#else
    m_hDll = dlopen(KLOG_DLL_NAME, RTLD_NOW);
    auto resolve = [this](const char *name) { return dlsym(m_hDll, name); };
#endif
    if (!m_hDll)
        return 0;
    m_TracePrinterInstance = reinterpret_cast<kk::TracePrinterInstanceFun>(resolve("TracePrinterInstance"));
    m_NewTraceLoader = reinterpret_cast<kk::NewTraceLoaderFun>(resolve("NewTraceLoader"));
    m_DeleteTraceLoader = reinterpret_cast<kk::DeleteTraceLoaderFun>(resolve("DeleteTraceLoader"));
    if (!m_TracePrinterInstance || !m_NewTraceLoader || !m_DeleteTraceLoader)
        return FreeTraceDll();
    return 1;
}

/// 先卸载模块，再清空缓存的入口指针。
inline int KKTracePackage::TraceLibrary::FreeTraceDll()
{
    if (m_hDll)
    {
#ifdef _WIN32
        ::FreeLibrary(static_cast<HMODULE>(m_hDll));
#else
        dlclose(m_hDll);
#endif
    }
    m_hDll = nullptr;
    m_TracePrinterInstance = nullptr;
    m_NewTraceLoader = nullptr;
    m_DeleteTraceLoader = nullptr;
    return 0;
}

namespace kk
{
#ifdef KLOGLIB_EXPORTS
extern "C"
{
    KLOGLIB_API TracePrinter *TracePrinterInstance();
    KLOGLIB_API TraceLoader *NewTraceLoader(bool, int, const string &, const string &, const string &,
                                            const string &, int, const char *, ...);
    KLOGLIB_API void DeleteTraceLoader(TraceLoader *);
}
#else
/// 旧工厂函数同样经运行时入口调用，消费端不引用 __imp_ 符号。
inline TracePrinter *TracePrinterInstance()
{
    auto create = KKTracePackage::TraceLibrary::instance()->m_TracePrinterInstance;
    return create ? create() : nullptr;
}
template <class... Args>
inline TraceLoader *NewTraceLoader(bool track, int level, const string &label, const string &module,
                                   const string &file, const string &function, int line, const char *format,
                                   Args... args)
{
    auto create = KKTracePackage::TraceLibrary::instance()->m_NewTraceLoader;
    return create ? create(track, level, label, module, file, function, line, format, args...) : nullptr;
}
inline void DeleteTraceLoader(TraceLoader *loader)
{
    auto destroy = KKTracePackage::TraceLibrary::instance()->m_DeleteTraceLoader;
    if (destroy && loader)
        destroy(loader);
}
#endif
}
