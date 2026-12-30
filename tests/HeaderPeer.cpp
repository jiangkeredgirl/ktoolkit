/*****************************************************************//**
 * \file HeaderPeer.cpp
 * \brief 跨翻译单元验证，单独包含 SDK 入口，不链接额外工具库。
 * \author jiangke
 * \date December 2026
 ***********************************************************************/
#include "macrotostring.h"
#include "kcommon.h"
#include "klogcustomsetting.h"
#include "traceprinter.h"
#include "traceloader.h"
#include "tcpclient.h"
#include "tcpserver.h"
#include "serialport.h"
#include "serialportk.h"

#if defined(_WINDOWS_) || defined(_WINSOCKAPI_) || defined(_WINSOCK2API_)
#error Common and interface headers must not import the Windows SDK
#endif

#include "TcpPackage.h"
#include "TracePackage.h"
#include "spdlogwrapper.h"
#include "klogspd.h"
#include "klogdump.h"
#ifdef _WIN32
#include "kcommonfunction_win.h"
#endif

/// 同一可执行程序的各翻译单元应共享单例和默认日志对象。
bool sameHeaderObjects(const void* logger, const void* network, const void* trace)
{
#ifdef _WIN32
    // 仅取地址验证系统函数能够链接，不调用提权或启动批处理的接口。
    auto* volatile restart = &RestartAsAdmin;
    auto* volatile launch = &RunScriptElevated;
    if (!restart || !launch)
        return false;
#endif
    return logger == klog_detail::findLogger("default_logger").get()
        && network == TcpLibrary::instance() && trace == KKTracePackage::TraceLibrary::instance();
}
