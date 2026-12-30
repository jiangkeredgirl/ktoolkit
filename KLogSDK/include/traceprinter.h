/*****************************************************************//**
 * \file traceprinter.h
 * \brief Trace 配置、日志记录和抽象打印接口。平台查询和动态工厂由 TracePackage.h 提供。
 * \author jiangke
 * \date December 2026
 ***********************************************************************/
#pragma once
#include <cstdarg>
#include <cstdio>
#include <sstream>
#include <locale>

#ifndef KLOGLIB_API
#if defined(_WIN32)
#ifdef KLOGLIB_EXPORTS
#define KLOGLIB_API __declspec(dllexport)
#else
#define KLOGLIB_API
#endif
#else
#define KLOGLIB_API __attribute__((visibility("default")))
#endif
#endif

#include <string>
#include <map>
#include <cstdint>
using namespace std;

namespace kk
{
struct TraceConfig
{
    bool trace_out{};
    bool track_out{};
    bool output_compile{};
    bool output_console{};
    bool output_file{};
    bool output_socket{};
    bool output_com{};
    bool file_level{};  ///< 是否分等级显示
    bool file_module{}; ///< 是否分模块显示
    bool file_date{};   ///< 是否分日期显示
    bool async{};
    bool head{};
    bool head_index{};
    bool head_functrack{};
    bool head_functime{};
    bool head_level{};
    bool head_label{};
    bool head_threadid{};
    bool head_processname{};
    bool head_modulename{};
    bool head_filename{};
    bool head_funcname{};
    bool head_line{};
    bool head_datetime{};
    bool head_runtime{};
    bool head_async{};
    int valid_level{};         // 有效输出等级
    int valid_console_level{}; // 控制台有效输出等级
    int console_format{};      // 默认 0 json模式， 1 print或者cout模式
    int trace_file_size{};
    string head_label_text;
    string trace_file_dir;
    string trace_com_name;
    map<int /*level*/, bool> level_on_off;
    string trace_server_ip;
    int trace_server_control_port = 0;
    int trace_server_sync_trace_port = 0;
    int trace_server_async_trace_port = 0;
#if defined(KLOGLIB_EXPORTS)
    TraceConfig();
#else
    TraceConfig() = default;
#endif
};

struct TraceEntry
{
    bool is_track = false;
    int64_t index = 0;     ///< log序号
    string functrack;      ///< function follow flag >>	or <<
    int64_t functime = 0;  ///< 函数体执行时间
    int level = 0;         ///< log等级
    string label;          ///< log标识
    string threadid;       ///< 线程id
    string processname;    ///< 进程名
    string modulename;     ///< 模块名
    string filename;       ///< file name;
    string funcname;       ///< function name;
    int line = 0;          ///< line number;
    int64_t datetime = 0;  ///< log打印日期时间
    int64_t runtime = 0;   ///< log打印时程序运行时间
    bool async = false;    ///< 是否为异步log
    bool synclock = false; ///< 同步模式下是否加锁
    string content;        ///< log内容
    const string &trace_json_text();
    const string &trace_console_text();

  private:
    string trace_json_text_;
    string trace_console_text_;
};

class TracePrinter
{
  public:
    virtual int TraceOutLog(bool is_track, int level, const string &label, const string &module_name,
                            const string &file_name, const string &func_name, int line, const char *log_format,
                            ...) = 0;
    virtual const TraceConfig &trace_config() const = 0;
    virtual const TraceConfig &trace_config(const TraceConfig &config) = 0;
    virtual int WaitTraceThreadEnd() = 0;
    virtual int CreateKlogConsole() = 0;
    virtual int GenerateDumpInfo() = 0;
    virtual int SetKlogConsoleUTF8() = 0;

    /// 调用模块名查询时请直接包含 TracePackage.h，平台实现随该头内联编译。
    static string GetModuleName();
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
};

typedef TracePrinter *(*TracePrinterInstanceFun)(void);
}

#ifndef KLOGLIB_EXPORTS
namespace kk
{
/// 仅处理 JSON 文本转义，多字节 UTF-8 内容原样保留。
inline std::string traceQuote(const std::string &text)
{
    std::string out = "\"";
    constexpr char digits[] = "0123456789abcdef";
    for (unsigned char c : text)
    {
        if (c < 32)
        {
            out += "\\u00";
            out += digits[c >> 4];
            out += digits[c & 15];
        }
        else
        {
            if (c == '"' || c == '\\')
                out += '\\';
            out += static_cast<char>(c);
        }
    }
    return out + '"';
}

/// 按声明顺序序列化，避免使用 SDK 之外的 JSON 库。
inline const string &TraceEntry::trace_json_text()
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::boolalpha << '{' << "\"is_track\":" << is_track << ",\"index\":" << index
        << ",\"functrack\":" << traceQuote(functrack) << ",\"functime\":" << functime << ",\"level\":" << level
        << ",\"label\":" << traceQuote(label) << ",\"threadid\":" << traceQuote(threadid)
        << ",\"processname\":" << traceQuote(processname) << ",\"modulename\":" << traceQuote(modulename)
        << ",\"filename\":" << traceQuote(filename) << ",\"funcname\":" << traceQuote(funcname)
        << ",\"line\":" << line << ",\"datetime\":" << datetime << ",\"runtime\":" << runtime
        << ",\"async\":" << async << ",\"synclock\":" << synclock << ",\"content\":" << traceQuote(content)
        << '}';
    trace_json_text_ = out.str();
    return trace_json_text_;
}

/// 独立调用时返回带来源的可读文本，厂商 DLL 的输出仍由 DLL 自身控制。
inline const string &TraceEntry::trace_console_text()
{
    trace_console_text_ = "[" + label + "][" + filename + ":" + std::to_string(line) + "] " + content;
    return trace_console_text_;
}
}
#endif
