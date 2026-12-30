/***************************************************************//**
 * \file klogprocessapi.h
 * \brief 选举进程日志管理模块，并校验版本化函数表。
 * \author jiangke
 * \date December 2026
 *******************************************************************/
#pragma once
#include "klogdirectory.h"
#include <atomic>
#include <cstdint>
#include <mutex>
#ifdef _WIN32
extern "C" IMAGE_DOS_HEADER __ImageBase;
#endif
namespace klog_detail
{
enum class Command : uint32_t
{
    Start,
    Reset,
    Switch,
    Flush,
    Root,
    Instance,
    Current,
    File,
    Id,
    Generation,
    Count,
    Level,
    SetLevel,
    Shutdown,
    BindConsole,
    BindNewConsole
};
/** \brief ABI v1。调用者提供缓冲区，所有字符串为 UTF-8，不跨 CRT 传递对象或异常。 */
struct Api
{
    uint32_t size, version;
    void (*write)(int32_t, const char *, const char *, uint64_t) noexcept;
    int64_t (*request)(Command, const char *, int32_t, int32_t, char *, uint64_t) noexcept;
};
inline std::atomic<const Api *> published{nullptr};
#ifdef _WIN32
inline HMODULE self()
{
    return reinterpret_cast<HMODULE>(&__ImageBase);
}
inline bool executable()
{
    return self() == GetModuleHandleW(nullptr);
}
/// \brief 只返回已当选模块的接口。调用方须检查版本与结构长度。
extern "C" __declspec(dllexport) inline const Api *__cdecl KLogGetProcessApiV1() noexcept
{
    return published.load(std::memory_order_acquire);
}
struct Resource
{
    HANDLE h;
    explicit Resource(HANDLE v) : h(v)
    {
        if (!h)
            throw std::runtime_error("KLog kernel object unavailable");
    }
    Resource(const Resource &) = delete;
    ~Resource()
    {
        if (h)
            CloseHandle(h);
    }
};
struct Election
{
    Resource mutex;
    explicit Election(const std::wstring &name) : mutex(CreateMutexW(nullptr, FALSE, name.c_str()))
    {
        auto result = WaitForSingleObject(mutex.h, 15000);
        if (result != WAIT_OBJECT_0 && result != WAIT_ABANDONED)
            throw std::runtime_error("KLog election timeout");
    }
    ~Election() { ReleaseMutex(mutex.h); }
};
struct Registration
{
    uint64_t birthTime;
    uint32_t process;
    uint32_t version;
    uintptr_t module;
};
/** \brief 仅首次调用进入选举。默认令牌 DACL、会话、PID 和创建时间隔离进程。
 *  \param local 当前模块内的静态函数表。DLL 首次业务调用才参与，禁止在 DllMain 调用。
 *  \return 所属进程唯一的日志接口。校验失败时拒绝启动第二个运行时。
 */
inline const Api *elect(const Api *local)
{
    const auto start = birth();
    const auto key = L"Local\\Gestala.KLog." + std::to_wstring(pid()) + L"." + std::to_wstring(start);
    Election lock(key + L".mutex");
    Resource section(CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Registration),
                                        (key + L".owner").c_str()));
    struct View
    {
        Registration *data;
        ~View()
        {
            if (data)
                UnmapViewOfFile(data);
        }
    } view{static_cast<Registration *>(MapViewOfFile(section.h, FILE_MAP_WRITE, 0, 0, sizeof(Registration)))};
    if (!view.data)
        throw std::runtime_error("KLog registry inaccessible");
    auto info = *view.data;
    if (info.module)
    {
        if (info.birthTime != start || info.process != pid() || info.version != 1)
            throw std::runtime_error("KLog registry mismatch");
        HMODULE verified = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                    GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCWSTR>(info.module), &verified) ||
            reinterpret_cast<uintptr_t>(verified) != info.module)
            throw std::runtime_error("KLog owner unavailable");
        auto query =
            reinterpret_cast<decltype(&KLogGetProcessApiV1)>(GetProcAddress(verified, "KLogGetProcessApiV1"));
        const Api *api = query ? query() : nullptr;
        if (!api || api->version != 1 || api->size != sizeof(Api))
            throw std::runtime_error("KLog ABI mismatch");
        return api;
    }
    if (!executable())
    {
        HMODULE pinned = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                reinterpret_cast<LPCWSTR>(self()), &pinned))
            throw std::runtime_error("KLog cannot pin owner");
    }
    published.store(local, std::memory_order_release);
    *view.data = {start, pid(), 1, reinterpret_cast<uintptr_t>(self())};
    // 所有者与映射共存至进程结束。普通 DLL 在离开选举时立即释放映射和句柄。
    static Resource lifetime(section.h);
    section.h = nullptr;
    return local;
}
/// \brief 完整路径仅作为进程内模块标识，不作为日志输出路径。
inline std::string modulePath(HMODULE module)
{
    wchar_t path[32768]{};
    DWORD n = GetModuleFileNameW(module, path, 32768);
    if (!n || n >= 32768)
        throw std::runtime_error("KLog module path");
    return pathUtf8(fs::path(path));
}
inline std::string moduleName(HMODULE module)
{
    return pathUtf8(fs::u8path(modulePath(module)).filename());
}
/// \brief Windows 文件名按不区分大小写比较，避免大小写不同的 DLL 共用文件。
inline bool sameModuleFilename(const std::string &a, const std::string &b)
{
    return CompareStringOrdinal(fs::u8path(a).c_str(), -1, fs::u8path(b).c_str(), -1, TRUE) == CSTR_EQUAL;
}
#else
inline bool sameModuleFilename(const std::string &a, const std::string &b)
{
    return a == b;
}
inline bool executable()
{
    return true;
}
inline const Api *elect(const Api *local)
{
    published.store(local);
    return local;
}
#endif
} // namespace klog_detail
