/***************************************************************//**
 * \file klogdirectory.h
 * \brief 管理日志实例目录的创建、身份校验与清理。
 * \author jiangke
 * \date December 2026
 *******************************************************************/
#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#endif
#include <filesystem>
#include <cstdint>
#include <set>
#include <memory>
#include <vector>
#include <random>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>
#include <stdexcept>

namespace klog_detail
{
namespace fs = std::filesystem;
/// \brief C++17 和 C++20 的 u8string 元素类型不同，跨模块边界统一使用 UTF-8 字节。
inline std::string pathUtf8(const fs::path& value)
{
    const auto bytes = value.u8string();
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}
/// \brief 已规范化的绝对路径按需启用 Windows 扩展长度语法，包括 UNC 共享。
inline fs::path nativePath(const fs::path &value)
{
#ifdef _WIN32
    const auto &path = value.native();
    if (value.is_absolute() && path.size() >= 240 && path.compare(0, 4, L"\\\\?\\") != 0)
    {
        if (path.compare(0, 2, L"\\\\") == 0)
            return fs::path(L"\\\\?\\UNC\\" + path.substr(2));
        return fs::path(L"\\\\?\\" + path);
    }
#endif
    return value;
}
inline unsigned long pid()
{
#ifdef _WIN32
    return GetCurrentProcessId();
#else
    return static_cast<unsigned long>(getpid());
#endif
}
/// \brief 将进程创建时间加入标识，区分同一 PID 的不同生命周期。
inline uint64_t birth()
{
#ifdef _WIN32
    FILETIME a{}, b{}, c{}, d{};
    if (!GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d))
        throw std::runtime_error("GetProcessTimes");
    return (uint64_t(a.dwHighDateTime) << 32) | a.dwLowDateTime;
#else
    static const auto started = std::chrono::system_clock::now().time_since_epoch().count();
    return started;
#endif
}
inline std::string token()
{
    std::random_device r;
    char s[40]{};
    std::snprintf(s, sizeof s, "%08x%08x%08x%08x", r(), r(), r(), r());
    return s;
}
#ifdef _WIN32
/** \brief 清理期间禁止改名及替换，实例存续期间允许改名但保持对象引用，遇到重解析点一律拒绝。 */
struct LockedPath
{
    HANDLE h = INVALID_HANDLE_VALUE;
    BY_HANDLE_FILE_INFORMATION info{};
    explicit LockedPath(const fs::path &path, bool erase = false, bool shareDelete = false)
    {
        h = CreateFileW(nativePath(path).c_str(),
                        FILE_READ_ATTRIBUTES | (erase ? DELETE : 0),
                        FILE_SHARE_READ | FILE_SHARE_WRITE | (shareDelete ? FILE_SHARE_DELETE : 0),
                        nullptr, OPEN_EXISTING,
                        FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        if (h == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(h, &info) ||
            (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
        {
            if (h != INVALID_HANDLE_VALUE)
                CloseHandle(h);
            throw std::runtime_error("KLog: unsafe or inaccessible path");
        }
    }
    LockedPath(const LockedPath &) = delete;
    ~LockedPath() { CloseHandle(h); }
    bool directory() const { return (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0; }
    std::string id() const
    {
        return std::to_string(info.dwVolumeSerialNumber) + "-" + std::to_string(info.nFileIndexHigh) + "-" +
               std::to_string(info.nFileIndexLow);
    }
    /// \brief 仅对已验证的句柄设置删除标志，不按路径重新打开。
    void remove()
    {
        FILE_DISPOSITION_INFO flag{TRUE};
        if (!SetFileInformationByHandle(h, FileDispositionInfo, &flag, sizeof flag))
            throw std::runtime_error("KLog: delete denied");
    }
};
#endif

/** \brief 一个成功的 InitLog 对应一个独占目录。仅创建者持有的目录句柄可授权清理。 */
struct Directory
{
    fs::path root, path;
    std::string uuid;
    std::set<fs::path> children;
    unsigned long creator = pid();
#ifdef _WIN32
    std::unique_ptr<LockedPath> pin;
#else
    std::unique_ptr<DIR, decltype(&closedir)> pin{nullptr, closedir};
#endif
    /// \brief 同时识别时间戳和旧版随机后缀，仅用于拒绝嵌套，不能据此授权删除。
    static bool instanceName(const fs::path &part)
    {
        const auto name = pathUtf8(part);
        if (name.size() > 33 && name[name.size() - 33] == '_' &&
            name.find_first_not_of("0123456789abcdefABCDEF", name.size() - 32) == std::string::npos)
            return true;
        constexpr char pattern[] = "_00000000_00.00.00.000";
        constexpr auto length = sizeof(pattern) - 1;
        if (name.size() <= length)
            return false;
        auto suffix = name.substr(name.size() - length);
        for (char &c : suffix)
            if (c >= '0' && c <= '9')
                c = '0';
        return suffix == pattern;
    }
    /// \brief 原子创建独占目录。同毫秒冲突时逐毫秒顺延，跨秒或跨日时重新计算本地时间。
    static fs::path reserveInstance(const fs::path &root, const std::string &exe,
                                    std::chrono::system_clock::time_point now)
    {
        using namespace std::chrono;
        for (int attempt = 0; attempt < 1000; ++attempt, now += milliseconds(1))
        {
            const auto second = floor<seconds>(now);
            const auto stamp = system_clock::to_time_t(second);
            std::tm tm{};
#ifdef _WIN32
            if (localtime_s(&tm, &stamp) != 0)
#else
            if (!localtime_r(&stamp, &tm))
#endif
                throw std::runtime_error("invalid KLog timestamp");
            char day[16]{}, time[24]{}, fraction[8]{};
            std::strftime(day, sizeof day, "%Y-%m-%d", &tm);
            std::strftime(time, sizeof time, "%Y%m%d_%H.%M.%S", &tm);
            const auto ms = duration_cast<milliseconds>(now - second).count();
            std::snprintf(fraction, sizeof fraction, ".%03d", static_cast<int>(ms));
            const auto date = root / day;
            fs::create_directories(date);
            if (fs::canonical(date).parent_path() != root)
                throw std::runtime_error("redirected date folder");
            const auto candidate = date / fs::u8path(exe + "_" + time + fraction);
            if (fs::create_directory(nativePath(candidate)))
                return candidate;
        }
        throw std::runtime_error("KLog directory collision");
    }
    /// \brief 新根目录不得位于其他实例或待清理的旧目录内。
    static Directory create(const std::string &input, const std::string &exe, const fs::path &old)
    {
        if (input.empty())
            throw std::invalid_argument("empty log root");
        Directory d;
        d.root = fs::weakly_canonical(fs::absolute(fs::u8path(input)));
        for (auto p = d.root; !p.empty(); p = p.parent_path())
        {
            if (p == old || (!old.empty() && fs::exists(p) && fs::equivalent(p, old)) ||
                instanceName(p.filename()))
                throw std::invalid_argument("nested KLog root");
            if (p == p.root_path())
                break;
        }
        d.uuid = token();
        fs::create_directories(d.root);
        d.root = fs::canonical(d.root);
        d.path = reserveInstance(d.root, exe, std::chrono::system_clock::now());
#ifdef _WIN32
        d.pin = std::make_unique<LockedPath>(d.path, false, true);
        if (!d.pin->directory())
            throw std::runtime_error("invalid instance");
#else
        d.pin.reset(opendir(d.path.c_str()));
        if (!d.pin)
            throw std::runtime_error("invalid instance");
#endif
        if (!fs::create_directory(nativePath(d.path / "crash")))
            throw std::runtime_error("cannot create crash directory");
        d.children.emplace("crash");
        return d;
    }
#ifdef _WIN32
    /** \brief 先完整验证子树再删除。保持父目录与子项句柄，拒绝链接、嵌套实例及被占用的文件。 */
    void collect(const fs::path &folder, std::vector<std::unique_ptr<LockedPath>> &nodes, bool top) const
    {
        for (const auto &entry : fs::directory_iterator(nativePath(folder)))
        {
            nodes.push_back(std::make_unique<LockedPath>(entry.path(), true));
            if (nodes.back()->directory())
            {
                if (!top || !children.count(entry.path().filename()))
                    throw std::runtime_error("unexpected KLog subdirectory");
                collect(entry.path(), nodes, false);
            }
        }
    }
#endif
    /** \brief 仅在实例关闭且创建进程与目录身份匹配时清除，失败保留，绝不回退到删除根目录。 */
    bool erase() noexcept
    {
        try
        {
            if (!pin || creator != pid() || path.empty() || root.empty() || path.parent_path().parent_path() != root ||
                path == root || path == path.root_path())
                return false;
#ifdef _WIN32
            std::vector<std::unique_ptr<LockedPath>> ancestors;
            auto part = path.root_path();
            for (const auto &segment : path.parent_path().relative_path())
            {
                part /= segment;
                ancestors.push_back(std::make_unique<LockedPath>(part));
            }
            LockedPath dir(path, true);
            if (!dir.directory() || dir.id() != pin->id())
                return false;
            std::vector<std::unique_ptr<LockedPath>> nodes;
            collect(path, nodes, true);
            while (!nodes.empty())
            {
                nodes.back()->remove();
                nodes.pop_back();
            }
            dir.remove();
            pin.reset();
#else
            struct stat st{}, original{};
            if (fs::canonical(path) != path || lstat(path.c_str(), &st) != 0 || !S_ISDIR(st.st_mode) ||
                fstat(dirfd(pin.get()), &original) != 0 || original.st_dev != st.st_dev ||
                original.st_ino != st.st_ino)
                return false;
            for (auto &e : fs::recursive_directory_iterator(path))
                if (e.is_symlink() || (e.is_directory() && !children.count(e.path().lexically_relative(path))))
                    return false;
            fs::remove_all(path);
            pin.reset();
#endif
            return true;
        }
        catch (...)
        {
            return false;
        }
    }
};
} // namespace klog_detail
