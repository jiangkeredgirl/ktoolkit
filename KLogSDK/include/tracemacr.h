/*****************************************************************//**
 * \file tracemacr.h
 * \brief Trace 宏定义。实际输出日志使用 kloglib.h。
 * \author jiangke
 * \date December 2026
 ***********************************************************************/
#pragma once
#include "klogcustomsetting.h"
#include <cassert>
#include <sstream>

// 定义一些常用的trace宏
// c风格char类型 编译期可以去掉trace代码
#define KlogError(log_format, ...)          Trace(TRACE_ERROR,          log_format, ##__VA_ARGS__)
#define KlogWarn(log_format, ...)           Trace(TRACE_WARNING,        log_format, ##__VA_ARGS__)
#define KlogOK(log_format, ...)             Trace(TRACE_OK,             log_format, ##__VA_ARGS__)
#define KlogNotice(log_format, ...)         Trace(TRACE_NOTICE,         log_format, ##__VA_ARGS__)
#define KlogInfo(log_format, ...)           Trace(TRACE_INFO,           log_format, ##__VA_ARGS__)
#define KlogDebug(log_format, ...)          Trace(TRACE_DEBUG,          log_format, ##__VA_ARGS__)
#define KlogTemp(log_format, ...)           Trace(TRACE_TEMP,           log_format, ##__VA_ARGS__)

// c++风格char类型 编译期不可以去掉trace代码
#define KlogErrorCout                       TraceCout(TRACE_ERROR     )
#define KlogWarnCout                        TraceCout(TRACE_WARNING   )
#define KlogOKCout                          TraceCout(TRACE_OK        )
#define KlogNoticeCout                      TraceCout(TRACE_NOTICE    )
#define KlogInfoCout                        TraceCout(TRACE_INFO      )
#define KlogDebugCout                       TraceCout(TRACE_DEBUG     )
#define KlogTempCout                        TraceCout(TRACE_TEMP      )

//c 风格char类型 函数进入退出trace
#define KlogTrack(log_format, ...)          TraceTrack(TRACE_TRACk,  log_format, ##__VA_ARGS__)
//c++ 风格char类型 函数进入退出trace
#define KlogTrackCout                       TraceTrackCout(TRACE_TRACk)

#define KlogWaitAsyncEnd                    TraceWaitAsyncEnd
#define KlogCreateStdout                    TraceCreateStdout
#define KlogSetStdoutUTF8                   TraceSetStdoutUTF8
#define KlogGenerateDump                    TraceGenerateDump

#define KKASSERT assert
#define KKVERIFY(x, r) if (!(x)){KlogError("%s", #x);return r;}


#if TRACE_OUT
/// c风格 编译期可以去掉trace代码
#define Trace(level, log_format, ...)               ((level) ? (KKTracePackage::TracePrinter::instance()->TraceOutLog(false, level, TRACE_LABEL, KKTracePackage::TracePrinter::GetModuleName(), KKTracePackage::TracePrinter::GetFileName(__FILE__), __FUNCTION__, __LINE__, log_format, ##__VA_ARGS__)) : 0)
/// c++风格 编译期不可以去掉trace代码
#define TraceCout(level)                            (KKTracePackage::TraceLoader(false, level, TRACE_LABEL, KKTracePackage::TracePrinter::GetModuleName(), KKTracePackage::TracePrinter::GetFileName(__FILE__), __FUNCTION__, __LINE__, nullptr).trace_stream())
#else
#define Trace(level, log_format, ...)
#define TraceCout(level) stringstream()
#endif // !TRACE_OUT

#if TRACK_OUT
/// c风格 编译期可以去掉trace代码
#define TraceTrack(level, log_format, ...)           KKTracePackage::TraceLoader TraceLoaderTrack(true, level, TRACE_LABEL, KKTracePackage::TracePrinter::GetModuleName(), KKTracePackage::TracePrinter::GetFileName(__FILE__), __FUNCTION__, __LINE__, log_format, ##__VA_ARGS__)
/// c++风格 编译期不可以去掉trace代码
#define TraceTrackCout(level)                        KKTracePackage::TraceLoader TraceLoaderTrack(true, level, TRACE_LABEL, KKTracePackage::TracePrinter::GetModuleName(), KKTracePackage::TracePrinter::GetFileName(__FILE__), __FUNCTION__, __LINE__, nullptr); TraceLoaderTrack.trace_stream()
#else
#define TraceTrack(level, log_format, ...)
#define TraceTrackCout(level) stringstream()
#endif // !TRACK_OUT

#define TraceWaitAsyncEnd                            KKTracePackage::TracePrinter::instance()->WaitTraceThreadEnd()
#define TraceCreateStdout                            KKTracePackage::TracePrinter::instance()->CreateKlogConsole()
#define TraceSetStdoutUTF8                           KKTracePackage::TracePrinter::instance()->SetKlogConsoleUTF8()
#define TraceGenerateDump                            KKTracePackage::TracePrinter::instance()->GenerateDumpInfo()


/// replace between of printf and trace
#define PRINTF_TO_KLOG         0                     ///< print function convert to klog function
#define KLOG_TO_PRINTF         0                     ///< klog function convert to print function

#if PRINTF_TO_KLOG
#define printf   TraceInfo
#define cout     TraceInfoCout
#define KLOG_TO_PRINTF         0
#endif // PRINTF_TO_KLOG

#if KLOG_TO_PRINTF
#include <iostream>
#define Trace(level, log_format, ...)                printf("\n");printf(log_format, ##__VA_ARGS__)
#define TraceTrack(level, log_format, ...)           printf("\n");printf(log_format, ##__VA_ARGS__)
#define TraceCout(level)                             std::cout << "\n";std::cout
#define TraceTrackCout(level)                        std::cout << "\n";std::cout
#define PRINTF_TO_KLOG          0
#endif // KLOG_TO_PRINT
