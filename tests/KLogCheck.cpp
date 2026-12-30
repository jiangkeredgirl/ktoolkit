/*****************************************************************//**
 * \file KLogCheck.cpp
 * \brief 只通过公开接口验证日志模块名、宏、文件输出及链接。
 * \author jiangke
 * \date December 2026
 ***********************************************************************/
#include "kcommon.h"
#include "kloglib.h"
#include "TcpPackage.h"
#include "klogdump.h"
#include "klogspd.h"
#include <fstream>
#include <iterator>

bool sameHeaderObjects(const void*, const void*, const void*);

/** \return 非零表示模块定位、日志初始化或内容校验失败。 */
int main()
{
    if (kk::TracePrinter::GetModuleName().empty())
        return 1;
    if (!klog_detail::findLogger("default_logger"))
        return 4;
    if (!sameHeaderObjects(klog_detail::findLogger("default_logger").get(),
                           TcpLibrary::instance(), KKTracePackage::TraceLibrary::instance()))
        return 5;
    kk::TraceConfig config;
    kk::TraceEntry entry;
    entry.content = "test\n\"";
    if (entry.trace_json_text().find("test\\u000a\\\"") == std::string::npos ||
        entry.trace_console_text().find(entry.content) == std::string::npos)
        return 6;
    // 只验证工厂入口链接和空指针行为，不连接任何设备。
    DeleteTcpClient(nullptr);
    DeleteTcpServer(nullptr);
    DeleteSerialPort(nullptr);
    DeleteSerialPortk(nullptr);
    kk::DeleteTraceLoader(nullptr);
    KlogInfo("KLogCheck %d", 1);
    LOG_INFO("KLogCheck");
    KSpdlog::FlushLog();
    const std::string path = "KLogCheck.log";
    auto logger = CreateLogger("check", false, true, false, false, false, path);
    if (!logger)
        return 2;
    LOGGER_INFO(logger, "message {}", 42);
    LOGGER_SUCCESS(logger, "target success {}", 17);
    LOGGERNAME_SUCCESS("check", "named success {}", 18);
    logger->set_level(spdlog::level::warn);
    LOGGERNAME_SUCCESS("check", "hidden success");
    DropLog();
    logger.reset();
    std::ifstream file(path);
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    if (text.find("[SUCCESS]") == std::string::npos || text.find("target success 17") == std::string::npos ||
        text.find("named success 18") == std::string::npos || text.find("hidden success") != std::string::npos ||
        text.find('\x1b') != std::string::npos)
        return 7;
    return text.find("message 42") == std::string::npos ? 3 : 0;
}
