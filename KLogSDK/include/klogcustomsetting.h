/*****************************************************************//**
 * \file klogcustomsetting.h
 * \brief Trace 日志等级、输出开关与标签。
 * \author jiangke
 * \date December 2026
 ***********************************************************************/
#pragma once
// 是否生成trace 函数
#define TRACE_OUT             1                     ///< 0 not output log, 1 output log
#define TRACK_OUT             1                     ///< whether output trace of function called
// 是否使用glog
#define USE_GLOG              0

// 预定义8种trace等级，数字越大输出等级越低
#define TRACE_TRACk           1                     ///< track out,0 not output
#define TRACE_ERROR           2                     ///< error out,0 not output
#define TRACE_WARNING         3                     ///< warning out,0 not output
#define TRACE_OK              4                     ///< ok out,0 not output
#define TRACE_NOTICE          5                     ///< notice out,0 not output
#define TRACE_INFO            6                     ///< info out,0 not output
#define TRACE_DEBUG           7                     ///< debug out,0 not output
#define TRACE_TEMP            8                     ///< temporary out,0 not output

// log 标签
#define TRACE_LABEL          ("kk")                 ///< my output label
