/*****************************************************************//**
 * \file traceloader.h
 * \brief 平台无关的流式日志接口。动态工厂由 TracePackage.h 提供。
 * \author jiangke
 * \date December 2026
 ***********************************************************************/
#pragma once
#include <sstream>
#include <string>

namespace kk
{
using std::string;
using std::stringstream;
class TraceLoader
{
  public:
    virtual stringstream &trace_stream() = 0;
};

typedef TraceLoader *(*NewTraceLoaderFun)(bool is_track, int level, const string &label,
                                          const string &module_name, const string &file_name,
                                          const string &func_name, int line, const char *log_format, ...);
typedef void (*DeleteTraceLoaderFun)(TraceLoader *loader);
}
