/*********************************************************************
 /*****************************************************************//**
  * \file   GenerateDumpInfo.h
 * \brief  windows程序crash时打印crash信息
 *
 * \author jiang
 * \date   2024.12.16
 *********************************************************************/

//#ifndef _M_IX86
//#error "The following code only works for x86!"
//#endif
//#ifndef _M_IX86
//#error "The following code only works for x86!"
//#endif

#pragma once
#include <string>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <Windows.h>
#include <DbgHelp.h>
#pragma comment(lib, "DbgHelp.lib")
//#include <char.h>
//#include "kcommon.h"

class GenerateDumpInfo
{
public:
    GenerateDumpInfo(){};
    ~GenerateDumpInfo(){};
public:
    static GenerateDumpInfo& instance()
    {
        static GenerateDumpInfo _instance;
        return _instance;
    }

    static int Generate(const std::string dumpFilePath)
    {        
        SYSTEMTIME stLocalTime;
        GetLocalTime(&stLocalTime);
        char szDumpFileName[MAX_PATH] = { 0 };
        char szStackFileName[MAX_PATH] = { 0 };
        sprintf(szDumpFileName, "%s/dump_%04d%02d%02d-%02d%02d%02d.dmp",
            dumpFilePath.c_str(), stLocalTime.wYear, stLocalTime.wMonth, stLocalTime.wDay,
            stLocalTime.wHour, stLocalTime.wMinute, stLocalTime.wSecond);
        sprintf(szStackFileName, "%s/dump_%04d%02d%02d-%02d%02d%02d.stack",
            dumpFilePath.c_str(), stLocalTime.wYear, stLocalTime.wMonth, stLocalTime.wDay,
            stLocalTime.wHour, stLocalTime.wMinute, stLocalTime.wSecond);

        DumpFileName() = szDumpFileName;
        StackFileName() = szStackFileName;

        // SetUnhandledExceptionFilter 只保存一个回调，后设置的会覆盖前一个，因此只注册一个合并后的回调
        SetUnhandledExceptionFilter(GenerateDumpInfo::UnhandledExceptionHandler);

        return 0;
    }

private:
    // 崩溃时依次：1.写 dmp 文件  2.写调用栈文件
    static LONG WINAPI UnhandledExceptionHandler(EXCEPTION_POINTERS* exceptionInfo)
    {
        if (IsDebuggerPresent())
        {
            return EXCEPTION_CONTINUE_SEARCH;
        }

        GenerateMiniDump(exceptionInfo);

        std::ofstream logFile(StackFileName(), std::ios::app);
        if (logFile.is_open())
        {
            logFile << "Exception code: 0x" << std::hex
                    << (exceptionInfo && exceptionInfo->ExceptionRecord ? exceptionInfo->ExceptionRecord->ExceptionCode : 0)
                    << std::dec << "\n";
            WriteStackTrace(logFile, exceptionInfo ? exceptionInfo->ContextRecord : NULL);
            logFile.close();
        }

        return EXCEPTION_EXECUTE_HANDLER;
    }

    static int GenerateMiniDump(PEXCEPTION_POINTERS pExceptionPointers)
    {
        // 定义函数指针
        typedef BOOL(WINAPI * MiniDumpWriteDumpT)(
            HANDLE,
            DWORD,
            HANDLE,
            MINIDUMP_TYPE,
            PMINIDUMP_EXCEPTION_INFORMATION,
            PMINIDUMP_USER_STREAM_INFORMATION,
            PMINIDUMP_CALLBACK_INFORMATION
            );
        // 从 "DbgHelp.dll" 库中获取 "MiniDumpWriteDump" 函数
        MiniDumpWriteDumpT pfnMiniDumpWriteDump = NULL;
        HMODULE hDbgHelp = LoadLibraryA("DbgHelp.dll");
        if (NULL == hDbgHelp)
        {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        pfnMiniDumpWriteDump = (MiniDumpWriteDumpT)GetProcAddress(hDbgHelp, "MiniDumpWriteDump");


        if (NULL == pfnMiniDumpWriteDump)
        {
            FreeLibrary(hDbgHelp);
            return EXCEPTION_CONTINUE_SEARCH;
        }
        // 创建 dmp 文件件
        HANDLE hDumpFile = CreateFileA(DumpFileName().c_str(), GENERIC_READ | GENERIC_WRITE,
                                      FILE_SHARE_WRITE | FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
        if (INVALID_HANDLE_VALUE == hDumpFile)
        {
            FreeLibrary(hDbgHelp);
            return EXCEPTION_CONTINUE_SEARCH;
        }
        // 写入 dmp 文件
        MINIDUMP_EXCEPTION_INFORMATION expParam;
        expParam.ThreadId = GetCurrentThreadId();
        expParam.ExceptionPointers = pExceptionPointers;
        expParam.ClientPointers = FALSE;
        pfnMiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(),
                             hDumpFile, MiniDumpWithDataSegs, (pExceptionPointers ? &expParam : NULL), NULL, NULL);
        // 释放文件
        CloseHandle(hDumpFile);
        FreeLibrary(hDbgHelp);
        return EXCEPTION_EXECUTE_HANDLER;
    }

    static void WriteStackTrace(std::ofstream& logFile, PCONTEXT contextRecord)
    {
        DWORD64 stack[100];
        unsigned int frames = 0;
        SYMBOL_INFO* symbol;
        HANDLE process;
        IMAGEHLP_LINE64 line;
        DWORD displacement;

        process = GetCurrentProcess();
        SymInitialize(process, NULL, TRUE);

        if (contextRecord != NULL)
        {
            // StackWalk64 会修改 CONTEXT，使用副本
            CONTEXT context = *contextRecord;
            STACKFRAME64 frame;
            memset(&frame, 0, sizeof(frame));
            DWORD machineType;
#if defined(_M_IX86)
            machineType = IMAGE_FILE_MACHINE_I386;
            frame.AddrPC.Offset = context.Eip;
            frame.AddrFrame.Offset = context.Ebp;
            frame.AddrStack.Offset = context.Esp;
#elif defined(_M_X64)
            machineType = IMAGE_FILE_MACHINE_AMD64;
            frame.AddrPC.Offset = context.Rip;
            frame.AddrFrame.Offset = context.Rbp;
            frame.AddrStack.Offset = context.Rsp;
#elif defined(_M_ARM64)
            machineType = IMAGE_FILE_MACHINE_ARM64;
            frame.AddrPC.Offset = context.Pc;
            frame.AddrFrame.Offset = context.Fp;
            frame.AddrStack.Offset = context.Sp;
#else
#error "Unsupported platform"
#endif
            frame.AddrPC.Mode = AddrModeFlat;
            frame.AddrFrame.Mode = AddrModeFlat;
            frame.AddrStack.Mode = AddrModeFlat;

            HANDLE thread = GetCurrentThread();
            while (frames < 100 &&
                   StackWalk64(machineType, process, thread, &frame, &context, NULL,
                               SymFunctionTableAccess64, SymGetModuleBase64, NULL))
            {
                if (frame.AddrPC.Offset == 0)
                {
                    break;
                }
                stack[frames++] = frame.AddrPC.Offset;
            }
        }
        else
        {
            void* rawStack[100];
            USHORT count = CaptureStackBackTrace(0, 100, rawStack, NULL);
            for (USHORT i = 0; i < count; i++)
            {
                stack[frames++] = (DWORD64)(rawStack[i]);
            }
        }
        symbol = (SYMBOL_INFO*)calloc(sizeof(SYMBOL_INFO) + 256 * sizeof(char), 1);
        if (symbol == NULL)
        {
            SymCleanup(process);
            return;
        }
        symbol->MaxNameLen = 255;
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);

        line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);

        for (unsigned int i = 0; i < frames; i++) {
            if (SymFromAddr(process, stack[i], 0, symbol))
            {
                logFile << symbol->Name << " - 0x" << std::hex << symbol->Address << std::dec;
            }
            else
            {
                logFile << "<unknown> - 0x" << std::hex << stack[i] << std::dec;
            }

            if (SymGetLineFromAddr64(process, stack[i], &displacement, &line)) {
                logFile << " at " << line.FileName << ":" << line.LineNumber;
            }

            logFile << "\n";
        }

        free(symbol);
        SymCleanup(process);

    }


private:
    // 函数内静态变量，避免静态成员在头文件中未定义导致链接错误(C++14 无 inline 变量)
    static std::string& DumpFileName()
    {
        static std::string name;
        return name;
    }
    static std::string& StackFileName()
    {
        static std::string name;
        return name;
    }
};

