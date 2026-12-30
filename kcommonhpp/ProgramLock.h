/*********************************************************************
 * \file   ProgramLock.h
 * \brief  程序锁，防止程序重复启动
 *
 * \author jiang
 * \date   2024.11.27
 *********************************************************************/
#pragma once

#include <iostream>
#include <mutex>
#include <thread>
#include <stdexcept>
#include <exception>
#include <chrono>
#include <atomic>
#include <string>

// C++ 标准库没有跨进程互斥量，此处是唯一必须用系统 API 的地方：
// Windows 用命名互斥体，其他平台用 flock 文件锁。
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

class ProgramLock
{
public:
    ProgramLock()
    {
#ifdef _WIN32
        // 创建互斥体，并立即记录是否已存在
        // （原实现在 isProgramRunning() 中才读取 GetLastError，中间任何系统调用都会覆盖它）
        m_hMutex = CreateMutexA(NULL, TRUE, "UniqueProgramMutex");
        m_already_running = (m_hMutex != NULL && GetLastError() == ERROR_ALREADY_EXISTS);
#else
        m_fd = ::open("/tmp/UniqueProgramMutex.lock", O_RDWR | O_CREAT, 0666);
        m_already_running = (m_fd >= 0 && ::flock(m_fd, LOCK_EX | LOCK_NB) != 0);
#endif
    }
    ~ProgramLock()
    {
        // 释放互斥体
#ifdef _WIN32
        if (m_hMutex)
        {
            CloseHandle(m_hMutex);
        }
#else
        if (m_fd >= 0)
        {
            ::close(m_fd);
        }
#endif
    }
    ProgramLock(const ProgramLock&) = delete;
    ProgramLock& operator=(const ProgramLock&) = delete;

    bool isProgramRunning()
    {
        // 如果互斥体已被获取，则说明程序已经在运行
        if (m_already_running)
        {
            std::cout << "程序已经在运行！" << std::endl;
        }
        return m_already_running;
    }

private:
#ifdef _WIN32
    HANDLE m_hMutex = NULL;
#else
    int m_fd = -1;
#endif
    bool m_already_running = false;
};

#if 0
void runProgram() {
    std::cout << "程序正在运行..." << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(10));  // 模拟程序运行
    std::cout << "程序运行完毕。" << std::endl;
}

int main() {
    try {
        ProgramLock lock;  // 程序锁定，防止重复启动

        runProgram();  // 模拟程序的主逻辑

    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << std::endl;
        return 1;  // 出现异常时返回错误码
    }

    return 0;  // 程序正常退出
}
#endif
