/*****************************************************************//**
 * \file kcommonfunction_win.h
 * \brief Windows 模块、管道、进程和 Shell 接口。仅由需要这些接口的 .cpp 直接包含。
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
#include <shellapi.h>
#include "kcommonfunction.h"

// MSVC 自动选择 Windows SDK 导入库，调用方无需添加链接设置。
#ifdef _MSC_VER
#pragma comment(lib, "User32.lib")
#pragma comment(lib, "Advapi32.lib")
#pragma comment(lib, "Shell32.lib")
#endif

/// 兼容旧接口：获取指定模块(DLL/EXE)文件名。hModule 为 NULL 时等同 GetProcessName()
inline string GetProcessName(HMODULE hModule)
{
    if (hModule == NULL)
    {
        return GetProcessName();
    }
    char szProcessName[MAX_PATH] = { 0 };
    GetModuleFileNameA(hModule, szProcessName, MAX_PATH);
    return std::filesystem::path(szProcessName).filename().string();
}

// 读取进程的输出
inline std::string ReadOutputFromPipe(HANDLE hReadPipe)
{
    std::string output;
    constexpr DWORD BUFFER_SIZE = 4096;
    char buffer[BUFFER_SIZE];
    DWORD bytesRead;

    while (true) {
        // 从管道读取数据
        BOOL success = ReadFile(hReadPipe, buffer, BUFFER_SIZE - 1, &bytesRead, nullptr);
        if (!success || bytesRead == 0) {
            break; // 读取完成或出错
        }
        buffer[bytesRead] = '\0'; // 添加字符串结束符
        output += buffer;
    }

    return output;
}

// 执行 BAT 脚本并获取输出
inline std::string ExecuteBatScript(const std::string& batFilePath)
{
    // 定义安全属性，允许管道句柄被子进程继承
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = nullptr;

    // 创建管道
    HANDLE hReadPipe, hWritePipe;
    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0)) {
        throw std::runtime_error("Failed to create pipe!");
    }

    // 设置标准输出的写端
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = hWritePipe;
    si.hStdError = hWritePipe; // 捕获错误输出
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE); // 使用父进程的标准输入

    ZeroMemory(&pi, sizeof(pi));

    // 创建进程
    if (!CreateProcessA(
            nullptr,                   // 不指定模块名，使用命令行
            const_cast<LPSTR>(batFilePath.c_str()), // BAT 文件路径
            nullptr,                   // 进程句柄不可继承
            nullptr,                   // 线程句柄不可继承
            TRUE,                      // 继承句柄
            0,                         // 无特殊标志
            nullptr,                   // 使用父进程环境变量
            nullptr,                   // 使用父进程工作目录
            &si,                       // 启动信息
            &pi                        // 进程信息
            )) {
        CloseHandle(hReadPipe);
        CloseHandle(hWritePipe);
        throw std::runtime_error("Failed to create process!");
    }

    // 关闭管道的写端，避免阻塞
    CloseHandle(hWritePipe);

    // 读取输出
    std::string output = ReadOutputFromPipe(hReadPipe);

    // 等待进程结束
    WaitForSingleObject(pi.hProcess, INFINITE);

    // 关闭句柄
    CloseHandle(hReadPipe);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    return output;
}

inline std::string runBatchFile1(const std::string& batFile) {
    // 创建管道用于读取标准输出
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;

    HANDLE hReadPipe, hWritePipe;
    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0)) {
        std::cerr << "CreatePipe failed!" << std::endl;
        return "";
    }

    // 设置启动信息
    STARTUPINFOA si;
    ZeroMemory(&si, sizeof(STARTUPINFOA));
    si.cb = sizeof(STARTUPINFOA);
    si.hStdOutput = hWritePipe;
    si.hStdError = hWritePipe;
    si.dwFlags = STARTF_USESTDHANDLES;

    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(PROCESS_INFORMATION));

    // 创建子进程
    std::string command = "cmd.exe /C " + batFile;
    if (!CreateProcessA(NULL, const_cast<LPSTR>(command.c_str()), NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        std::cerr << "CreateProcess failed!" << std::endl;
        CloseHandle(hReadPipe);
        CloseHandle(hWritePipe);
        return "";
    }

    // 关闭写端
    CloseHandle(hWritePipe);

    // 读取输出
    char buffer[4096];
    DWORD bytesRead;
    std::string result;
    while (ReadFile(hReadPipe, buffer, sizeof(buffer), &bytesRead, NULL) && bytesRead > 0) {
        result.append(buffer, bytesRead);
    }

    // 等待子进程结束
    WaitForSingleObject(pi.hProcess, INFINITE);

    // 关闭句柄
    CloseHandle(hReadPipe);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    return result;
}

inline bool IsRunAsAdmin() {
    BOOL isAdmin = FALSE;
    PSID adminGroupSid = NULL;

    // 创建管理员组的 SID
    SID_IDENTIFIER_AUTHORITY NtAuthority = SECURITY_NT_AUTHORITY;
    if (!AllocateAndInitializeSid(
            &NtAuthority, 2,
            SECURITY_BUILTIN_DOMAIN_RID,
            DOMAIN_ALIAS_RID_ADMINS,
            0, 0, 0, 0, 0, 0,
            &adminGroupSid)) {
        return false;
    }

    // 检查当前进程令牌是否属于管理员组
    CheckTokenMembership(NULL, adminGroupSid, &isAdmin);
    FreeSid(adminGroupSid);
    return isAdmin == TRUE;
}

inline void RestartAsAdmin() {
    CHAR szPath[MAX_PATH];
    GetModuleFileNameA(NULL, szPath, MAX_PATH); // 获取当前程序路径

    SHELLEXECUTEINFOA sei = { sizeof(sei) };
    sei.lpVerb = "runas";          // 关键参数：请求管理员权限
    sei.lpFile = szPath;            // 程序路径
    sei.nShow = SW_SHOWNORMAL;      // 显示模式

    if (!ShellExecuteExA(&sei)) {
        DWORD err = GetLastError();
        if (err == ERROR_CANCELLED) {
            MessageBoxA(NULL, "用户拒绝了管理员权限请求！", "错误", MB_ICONERROR);
        } else {
            MessageBoxA(NULL, "提权启动失败！", "错误", MB_ICONERROR);
        }
        ExitProcess(1);             // 提权失败则退出
    }
    ExitProcess(0);                 // 原进程退出，等待新进程启动
}

inline bool RunScriptElevated(const char* _scriptPath) {

    // 原实现直接取临时 wstring 的 c_str()，临时对象析构后指针悬空
    const std::wstring scriptPathStr = StringToWstring(_scriptPath);
    const wchar_t* scriptPath = scriptPathStr.c_str();
    HANDLE hToken;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &hToken)) {
        return false;
    }

    HANDLE hDupToken;
    if (!DuplicateTokenEx(hToken, TOKEN_ALL_ACCESS, NULL,
                          SecurityImpersonation, TokenPrimary, &hDupToken)) {
        CloseHandle(hToken);
        return false;
    }

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;

    // 设置命令行（注意空间分配）
    wchar_t cmdLine[MAX_PATH * 2];
    wcscpy_s(cmdLine, L"\"");
    wcscat_s(cmdLine, scriptPath);
    wcscat_s(cmdLine, L"\"");

    BOOL result = CreateProcessWithTokenW(
        hDupToken,
        LOGON_WITH_PROFILE,
        NULL,  // 应用程序名（使用命令行）
        cmdLine,
        0,     // 创建标志
        NULL,   // 环境块
        NULL,   // 当前目录
        &si,
        &pi
        );

    CloseHandle(hDupToken);
    CloseHandle(hToken);

    if (result) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return true;
    }
    return false;
}

/**
 * @brief 以管理员权限执行bat脚本，弹出UAC
 * @param batAbsPath 已经规范化的bat完整绝对路径(utf‑16 wstring)
 * @param batWorkDir bat所在目录
 * @return true 成功唤起UAC；false失败(取消UAC/找不到文件等)
 */
inline static bool runBatAsAdmin(const std::wstring& batAbsPath, const std::wstring& batWorkDir)
{
    SHELLEXECUTEINFOW sei{};
    sei.cbSize        = sizeof(SHELLEXECUTEINFOW);
    sei.lpVerb        = L"runas";
    sei.lpFile        = batAbsPath.c_str();
    sei.lpParameters  = nullptr;
    sei.lpDirectory   = batWorkDir.c_str();
    sei.nShow         = SW_SHOWNORMAL;
    sei.fMask         = SEE_MASK_NOCLOSEPROCESS;

    BOOL ok = ShellExecuteExW(&sei);
    if (!ok)
    {
        DWORD err = GetLastError();
        std::cerr << "[ERROR] ShellExecuteExW failed, err=" << err << std::endl;
        return false;
    }

    // 不需要等待就不要调用WaitForSingleObject，避免阻塞主线程
    // if (sei.hProcess != nullptr)
    // {
    //     WaitForSingleObject(sei.hProcess, INFINITE);
    //     CloseHandle(sei.hProcess);
    // }
    return true;
}

/**
 * @brief 获取当前exe所在目录（Win32原生，替代QCoreApplication::applicationDirPath）
 * @return exe所在目录，末尾不带反斜杠；失败返回空字符串
 */
inline static std::wstring getExeDirectory()
{
    WCHAR buf[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH)
        return L"";

    // 去掉exe文件名，只保留目录
    std::wstring exePath(buf);
    size_t pos = exePath.find_last_of(L"\\/");
    if (pos == std::wstring::npos)
        return L"";

    return exePath.substr(0, pos);
}

/**
 * @brief 原生实现execStartRunBat，无Qt依赖
 */
inline static bool execStartRunBat()
{
    std::wstring exeDir = getExeDirectory();
    if (exeDir.empty())
    {
        std::cerr << "[ERROR] 获取exe目录失败" << std::endl;
        return false;
    }

    std::wstring batRawRelative = L"../start_run.bat";
    std::wstring batAbsPath;

    if (!combineAndCanonicalPath(exeDir, batRawRelative, batAbsPath))
    {
        return false;
    }

    // 检查文件是否存在
    DWORD attr = GetFileAttributesW(batAbsPath.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY))
    {
        std::cerr << "[ERROR] bat文件不存在或不是文件" << std::endl;
        return false;
    }

    // 获取bat所在目录
    size_t pos = batAbsPath.find_last_of(L"\\/");
    std::wstring batWorkDir;
    if (pos != std::wstring::npos)
    {
        batWorkDir = batAbsPath.substr(0, pos);
    }

    std::wcout << L"bat完整路径：" << batAbsPath << std::endl;
    std::wcout << L"bat工作目录：" << batWorkDir << std::endl;

    bool ok = runBatAsAdmin(batAbsPath, batWorkDir);
    if (!ok)
    {
        std::cerr << "[ERROR] runBatAsAdmin failed" << std::endl;
    }
    return ok;
}

// 调用示例
// int main()
// {
//     execStartRunBat();
//     return 0;
// }

#endif // _WIN32
