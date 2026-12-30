/*********************************************************************
 * \file   kcommonfunction.h
 * \brief  常用函数
 *
 * \author jiang
 * \date   2023.06.01
 *********************************************************************/
#pragma once

#include <iostream>
#include <cstdio>
#include <array>
#include <memory>
#include <stdexcept>
#include <string>
#include <algorithm>
#include <cctype>
#include "kfile.h"

#ifdef _WIN32
#define KK_POPEN  _popen
#define KK_PCLOSE _pclose
#else
#include <unistd.h>
#define KK_POPEN  popen
#define KK_PCLOSE pclose
#endif

/// 当前可执行文件名(含扩展名)。
/// 使用 std::filesystem 解析路径，路径来源见 KFile::GetProgramPath()。
inline string GetProcessName()
{
    string process_name = std::filesystem::path(KFile::GetProgramPath()).filename().string();
    std::cout << "Process name: " << process_name << std::endl;
    return process_name;
}


/**
 * 小数点精度.
 */
inline double Precision(double value, int precision)
{
    stringstream ss;
    ss << fixed << setprecision(precision) << value;
    return stod(ss.str());
}

inline string Precision(string double_value, int precision)
{ 
    return to_string(Precision(stod(double_value), precision));
}

template <typename T>
inline std::string to_string_with_precision(const T a_value, const int precision = 6)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(precision) << a_value;
    return out.str();
}

template <typename T>
inline std::string to_string_with_precision(const T a_value, const int precision, const int set)
{
    std::ostringstream out;
    out << std::setprecision(precision) << std::setw(set) << setfill('0') << std::fixed << a_value;
    return out.str();
}

template <typename T>
inline std::string to_string_with_setw(const T a_value, const int set)
{
    std::ostringstream out;
    out << std::setw(set) << std::setfill('0') << std::fixed << a_value;
    return out.str();
}

inline double to_double(const std::string& valueAsString, const int precision = 3, const int set = 6)
{
    istringstream totalSString(valueAsString);
    double valueAsDouble = 0;
    // maybe use some manipulators
    totalSString >> std::setprecision(precision) >> std::setw(set) >> std::fixed >> valueAsDouble;
    if (!totalSString)
        throw std::runtime_error("Error converting to double");
    return valueAsDouble;
}

inline string BytesToString(const std::vector<std::byte>& bytes)
{
    // 输入
#if 0
    std::cout << "Byte array in hex: ";
    for (std::byte b : bytes)
    {
        std::cout << std::hex << std::setw(2) << std::setfill('0') << std::to_integer<int>(b) << " ";
    }
    std::cout << std::endl;
#endif
    // 创建一个 std::vector<std::byte> 并填充一些数据
    //std::vector<std::byte> bytes = {std::byte{0x48}, std::byte{0x65}, std::byte{0x6C}, std::byte{0x6C}, std::byte{0x6F}};  // "Hello" 的 ASCII 值
    // 创建一个 std::string 并将 bytes 转换到字符串
    std::string str;
    str.resize(bytes.size());  // 调整字符串大小以匹配字节数组的大小
    std::transform(bytes.begin(), bytes.end(), str.begin(), [](std::byte b) -> char { return std::to_integer<char>(b); });
    // 输出结果
#if 0
    std::cout << "String: " << str << std::endl;
#endif
    return str;
}

inline std::vector<std::byte> StringToBytes(const string& str)
{
    // 输入
#if 0
    std::cout << "String: " << str << std::endl;
#endif
    // 创建一个 std::string
    //std::string str = "Hello";
    // 创建一个 std::vector<std::byte> 来存储字节数据
    std::vector<std::byte> bytes;
    // 将字符串转换为 std::vector<std::byte>
    bytes.reserve(str.size());  // 预留空间以避免频繁分配内存
    for (char c : str)
    {
        bytes.push_back(std::byte(static_cast<unsigned char>(c)));
    }
    // 输出结果
#if 0
    std::cout << "Byte array in hex: ";
    for (std::byte b : bytes)
    {
        std::cout << std::hex << std::setw(2) << std::setfill('0') << std::to_integer<int>(b) << " ";
    }
    std::cout << std::endl;
#endif
    return bytes;
}

inline string BytesToHexString(const std::vector<std::byte>& bytes)
{
    std::stringstream ss;
    for (std::byte b : bytes)
    {
        ss << std::hex << std::setw(2) << std::setfill('0') << std::to_integer<int>(b) << " ";
    }
#if 0
    std::cout << "Byte array in hex: ";
    std::cout << ss.str();
    std::cout << std::endl;
    std::cout << "String: " << ss.str() << std::endl;
#endif
    return ss.str();
}

inline std::vector<std::byte> HexStringToBytes(const string& hexstr)
{
    std::vector<std::byte> bytes;
    std::stringstream ss(hexstr);
    std::string byteStr;
    while (ss >> byteStr)
    {
        // 将每个两字符的十六进制数转换为 byte
        std::byte byteValue = static_cast<std::byte>(std::stoi(byteStr, nullptr, 16));
        bytes.push_back(byteValue);
    }
#if 0
    std::cout << "String: " << hexstr << std::endl;
    std::cout << "Byte array in hex: ";
    for (std::byte b : bytes)
    {
        std::cout << std::hex << std::setw(2) << std::setfill('0') << std::to_integer<int>(b) << " ";
    }
    std::cout << std::endl;
#endif
    return bytes;
}

inline std::string StringToHexString(const std::string& str)
{
    std::vector<std::byte> bytes = StringToBytes(str);
    std::stringstream ss;
    for (std::byte b : bytes)
    {
        ss << std::hex << std::setw(2) << std::setfill('0') << std::to_integer<int>(b) << " ";
    }
#if 0
    std::cout << "Byte array in hex: ";
    std::cout << ss.str();
    std::cout << std::endl;
    std::cout << "String: " << ss.str() << std::endl;
#endif
    return ss.str();
}

inline string HexStringToString(const string& hexstr)
{
    std::vector<std::byte> bytes;
    std::stringstream ss(hexstr);
    std::string byteStr;
    while (ss >> byteStr)
    {
        // 将每个两字符的十六进制数转换为 byte
        std::byte byteValue = static_cast<std::byte>(std::stoi(byteStr, nullptr, 16));
        bytes.push_back(byteValue);
    }
#if 0
    std::cout << "String: " << hexstr << std::endl;
    std::cout << "Byte array in hex: ";
    for (std::byte b : bytes)
    {
        std::cout << std::hex << std::setw(2) << std::setfill('0') << std::to_integer<int>(b) << " ";
    }
    std::cout << std::endl;
#endif
    string str = BytesToString(bytes);
    return str;
}

inline bool isAlreadyRunning(const std::string& lockfile)
{
    //std::lock_guard<std::mutex> lock(std::mutex);  // 确保线程安全
    std::ifstream file(lockfile);
    if (file)
    {
        return true;  // 如果文件存在，表示程序已经启动
    }
    std::ofstream outFile(lockfile);  // 如果文件不存在，创建文件
    return false;
}

inline void cleanup(const std::string& lockfile)
{
    std::remove(lockfile.c_str());  // 程序退出时删除锁文件
}


/// from deepseek begin
inline std::string execCmd(const char* cmd)
{
    std::array<char, 128> buffer;
    std::string result;
    std::unique_ptr<FILE, int(*)(FILE*)> pipe(KK_POPEN(cmd, "r"), KK_PCLOSE);
    if (!pipe) {
        throw std::runtime_error("popen() failed!");
    }
    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    return result;
}

#if 0
std::string exec(const char* cmd) {
    std::array<char, 128> buffer;
    std::string result;
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd, "r"), pclose);
    if (!pipe) {
        throw std::runtime_error("popen() failed!");
    }
    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    return result;
}

int main() {
    try {
        // 替换为你的BAT脚本路径
        std::string output = exec("path/to/your/script.bat");
        std::cout << "Output:\n" << output << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
    return 0;
}
#endif


#ifndef _WIN32
// 非 Windows 平台：用 popen 执行脚本并捕获 stdout/stderr
inline std::string ExecuteBatScript(const std::string& batFilePath)
{
    return execCmd((batFilePath + " 2>&1").c_str());
}
#endif

#if 0
int main() {
    try {
        // 替换为你的 BAT 文件路径
        std::string batFilePath = R"(C:\path\to\your\script.bat)";
        std::string output = ExecuteBatScript(batFilePath);
        std::cout << "Output:\n" << output << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
    return 0;
}
#endif
/// from deepseek endif

/// from chatgpt begin
inline std::string runBatchFile(const std::string& batFile) {
    // 使用 _popen 执行批处理文件并读取其输出
    std::string result;
    char buffer[128];
#ifdef _WIN32
    const std::string command = "cmd.exe /C " + batFile;
#else
    const std::string command = "sh " + batFile;
#endif
    FILE* fp = KK_POPEN(command.c_str(), "r");

    if (fp == nullptr) {
        std::cerr << "Failed to open process!" << std::endl;
        return "";
    }

    // 读取命令输出
    while (fgets(buffer, sizeof(buffer), fp) != nullptr) {
        result += buffer;
    }

    // 关闭管道（popen 打开的流必须用 pclose 关闭，原实现用 fclose 会泄漏子进程句柄）
    KK_PCLOSE(fp);

    return result;
}

#if 0
int main() {
    std::string batFile = "scan_wifi.bat"; // 批处理文件路径
    std::string output = runBatchFile(batFile);

    std::cout << "Batch file output:\n" << output << std::endl;

    return 0;
}
#endif


#ifndef _WIN32
inline std::string runBatchFile1(const std::string& batFile)
{
    return execCmd(("sh " + batFile + " 2>&1").c_str());
}
#endif

#if 0
int main() {
    std::string batFile = "scan_wifi.bat"; // 批处理文件路径
    std::string output = runBatchFile(batFile);

    std::cout << "Batch file output:\n" << output << std::endl;

    return 0;
}
#endif
/// from chatgpt end

#ifndef _WIN32
/// 非 Windows：effective uid 为 0 视为管理员
inline bool IsRunAsAdmin() { return ::geteuid() == 0; }
inline void RestartAsAdmin()
{
    std::cerr << "RestartAsAdmin: 请使用 sudo 重新启动程序" << std::endl;
    std::exit(1);
}
inline bool RunScriptElevated(const char* scriptPath)
{
    return std::system((std::string("sudo \"") + scriptPath + "\"").c_str()) == 0;
}
#endif

inline std::string toLower(const std::string& input)
{
    std::string result = input;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return result;
}
#if 0
int main()
{
    std::string s = "Hello, WoRLD 123!";
    std::string lower = toLower(s);
    // lower = "hello, world 123!"
}
#endif


/**
 * 判断 src 是否包含 substr（忽略大小写）
 * @param src     源字符串（非空，函数内会处理空指针）
 * @param substr  子字符串
 * @return        true 如果包含，否则 false
 */
inline bool str_contains_ignore_case(const char *src, const char *substr) {
    // 处理空指针：简单起见返回 false（也可按需改为断言）
    if (!src || !substr) return false;

    // 空子串被认为是任何字符串的子串
    if (*substr == '\0') return true;

    // 遍历 src 的每个字符作为匹配起点
    for (; *src; ++src) {
        const char *s = src;
        const char *t = substr;

        // 逐字符不区分大小写比较
        while (*t && tolower((unsigned char)*s) == tolower((unsigned char)*t)) {
            ++s;
            ++t;
        }

        // 如果子串全部匹配成功，返回 true
        if (*t == '\0') return true;
    }

    return false;  // 未找到匹配
}


// #include <iostream>
// #include <filesystem>
// #include <string>

// namespace fs = std::filesystem;

/**
 * @brief 判断指定路径所在磁盘的剩余可用空间是否小于设定值
 * @param path 指定的文件或目录路径（如果为空，则获取当前程序所在目录）
 * @param thresholdBytes 设定的阈值（单位：字节），例如 10GB = 10ULL * 1024 * 1024 * 1024
 * @return true: 剩余空间 < 设定值 (空间不足)
 *         false: 剩余空间 >= 设定值 (空间充足) 或 获取空间时发生错误
 */
inline bool isDiskSpaceLow(const std::string& path, uintmax_t thresholdBytes) {
    try {
        // 如果未指定路径，默认获取当前程序所在的工作目录
        fs::path targetPath = path.empty() ? fs::current_path() : fs::path(path);

        // 获取磁盘空间信息
        fs::space_info spaceInfo = fs::space(targetPath);

        // 【核心】使用 available 而不是 free
        // available 已经扣除了系统保留空间、用户配额等限制，是当前进程实际可写入的字节数
        if (spaceInfo.available < thresholdBytes) {
            return true;
        }

    } catch (const fs::filesystem_error& e) {
        // 捕获路径不存在、权限不足等异常
        std::cerr << "获取磁盘空间失败: " << e.what() << std::endl;
        // 发生错误时返回 false，避免误触发空间不足逻辑，或者根据业务需求返回 true
        return false;
    }

    return false;
}
#if 0
int main() {
    // 设定阈值为 10GB
    const uintmax_t TEN_GB = 10ULL * 1024 * 1024 * 1024;

    // 测试1：检查当前程序所在目录
    if (isDiskSpaceLow("", TEN_GB)) {
        std::cout << "警告：当前磁盘剩余空间已不足 10GB！" << std::endl;
    } else {
        std::cout << "当前磁盘剩余空间充足。" << std::endl;
    }

    // 测试2：检查指定路径（Windows 示例）
    // Linux/macOS 下可替换为 "/" 或 "/home"
    if (isDiskSpaceLow("C:/", TEN_GB)) {
        std::cout << "警告：C盘剩余空间已不足 10GB！" << std::endl;
    }

    return 0;
}
#endif

/**
 * @brief 拼接路径并规范化，消除 ../ ./ ，得到真实绝对路径
 * @param baseDir 基础目录（exe目录）
 * @param relativePart 相对部分，例如 L"../start_run.bat"
 * @param outFullPath 输出规范化后的完整路径
 */
inline static bool combineAndCanonicalPath(const std::wstring& baseDir, const std::wstring& relativePart, std::wstring& outFullPath)
{
    if (baseDir.empty())
    {
        std::cerr << "[ERROR] combineAndCanonicalPath: baseDir is empty." << std::endl;
        return false;
    }

    std::filesystem::path combined(baseDir);
    combined /= relativePart;                 // 自动处理分隔符，相对部分为绝对路径时以其为准
    outFullPath = combined.lexically_normal().wstring();
    if (outFullPath.empty())
    {
        std::cerr << "[ERROR] combineAndCanonicalPath: canonicalize failed." << std::endl;
        return false;
    }
    return true;
}
