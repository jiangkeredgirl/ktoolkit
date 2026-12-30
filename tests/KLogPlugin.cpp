/***************************************************************//**
 * \file KLogPlugin.cpp
 * \brief 供隔离测试动态加载的日志调用模块。
 * \author jiangke
 * \date December 2026
 *******************************************************************/
#include "klogspd.h"
/// \brief 首次普通调用触发日志接入。切换和刷新都可以由非所有者发起。
extern "C" __declspec(dllexport) int TestKLog(unsigned op, const char *arg)
{
    try
    {
        if (op == 1 && !KSpdlog::InitLog(arg, spdlog::level::trace))
            return -1;
        if (op == 2)
            KSpdlog::FlushLog();
        if (op == 3)
            KSpdlog::Shutdown();
        if (op == 3)
            return 0;
        if (!op)
            LOG_INFO("plugin marker {}", arg);
        if (op == 4 && std::filesystem::u8path(KSpdlog::GetCurrentLogFile()) != std::filesystem::u8path(arg))
            return -1;
        return KSpdlog::GetInitCount() == 1 ? int(KSpdlog::GetGeneration()) : -1;
    }
    catch (...)
    {
        return -1;
    }
}
