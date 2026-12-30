/*********************************************************************
 * \file   kcommon.h
 * \brief  包含常用头文件、辅助函数、功能封装
 *
 * \author jiang
 * \date   2023.05.29
 *********************************************************************/
#pragma once

// 通用入口不改变调用方的字符集和 Windows 宏。平台实现头只在使用它的 .cpp 中直接包含。
#include "cstandard.h"
#include "ThreadAssist.h"
#include "ProducerConsumerTemplate.h"
#include "ktime.h"
#include "ktimer.h"
#include "kfile.h"
#include "kcommonfunction.h"
#include "FileLock.h"
