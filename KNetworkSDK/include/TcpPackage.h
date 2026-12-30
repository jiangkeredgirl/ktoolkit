/*****************************************************************//**
 * \file TcpPackage.h
 * \brief TCP、串口接口、动态库加载和工厂函数。
 * \author jiangke
 * \date December 2026
 ***********************************************************************/
#pragma once
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include "tcpclient.h"
#include "tcpserver.h"
#include "serialport.h"
#include "serialportk.h"

#define KNETWORK_USE_DYNAMIC_DLL 1

#if KNETWORK_USE_DYNAMIC_DLL
#if !defined(_WIN32)
#define KNETWORK_DLL_NAME "libLibNetwork.so"
#elif defined(_WIN64)
#ifdef _DEBUG
#define KNETWORK_DLL_NAME "LibNetwork_x64_Debug.dll"
#else
#define KNETWORK_DLL_NAME "LibNetwork_x64_Release.dll"
#endif
#else
#ifdef _DEBUG
#define KNETWORK_DLL_NAME "LibNetwork_x32_Debug.dll"
#else
#define KNETWORK_DLL_NAME "LibNetwork_x32_Release.dll"
#endif
#endif
#endif

class TcpLibrary
{
  private:
    TcpLibrary()
    {
        LoadTcpDll();
    }

  public:
    ~TcpLibrary()
    {
        FreeTcpDll();
    }

  public:
    static TcpLibrary *instance()
    {
        static TcpLibrary _instance;
        return &_instance;
    }

  public:
    ITcpServer *NewTcpServer(int port)
    {
        ITcpServer *server = nullptr;
        if (m_NewTcpServer)
        {
            server = m_NewTcpServer(port);
        }

        return server;
    }

    void DeleteTcpServer(ITcpServer *tcp_server)
    {
        if (m_DeleteTcpServer)
        {
            m_DeleteTcpServer(tcp_server);
        }
    }

    ITcpClient *NewTcpClient(void)
    {
        ITcpClient *client = nullptr;
        if (m_NewTcpClient)
        {
            client = m_NewTcpClient();
        }

        return client;
    }

    void DeleteTcpClient(ITcpClient *tcp_client)
    {
        if (m_DeleteTcpClient)
        {
            m_DeleteTcpClient(tcp_client);
        }
    }

    ISerialPort *NewSerialPort(void)
    {
        ISerialPort *client = nullptr;
        if (m_NewSerialPort)
        {
            client = m_NewSerialPort();
        }

        return client;
    }

    void DeleteSerialPort(ISerialPort *client)
    {
        if (m_DeleteSerialPort)
        {
            m_DeleteSerialPort(client);
        }
    }

    ISerialPortk *NewSerialPortk(void)
    {
        ISerialPortk *client = nullptr;
        if (m_NewSerialPortk)
        {
            client = m_NewSerialPortk();
        }

        return client;
    }

    void DeleteSerialPortk(ISerialPortk *client)
    {
        if (m_DeleteSerialPortk)
        {
            m_DeleteSerialPortk(client);
        }
    }

  private:
    /// 整套导出函数有效才允许创建对象，加载失败时清除所有入口。
    int LoadTcpDll()
    {
        if (m_hDll)
            return 1;
#ifdef _WIN32
        m_hDll = ::LoadLibraryA(KNETWORK_DLL_NAME);
        auto resolve = [this](const char *name) { return ::GetProcAddress(m_hDll, name); };
#else
        m_hDll = dlopen(KNETWORK_DLL_NAME, RTLD_NOW);
        auto resolve = [this](const char *name) { return dlsym(m_hDll, name); };
#endif
        if (!m_hDll)
            return 0;
        m_NewTcpClient = reinterpret_cast<NewTcpClientFun>(resolve("NewTcpClient"));
        m_DeleteTcpClient = reinterpret_cast<DeleteTcpClientFun>(resolve("DeleteTcpClient"));
        m_NewTcpServer = reinterpret_cast<NewTcpServerFun>(resolve("NewTcpServer"));
        m_DeleteTcpServer = reinterpret_cast<DeleteTcpServerFun>(resolve("DeleteTcpServer"));
        m_NewSerialPort = reinterpret_cast<NewSerialPortFun>(resolve("NewSerialPort"));
        m_DeleteSerialPort = reinterpret_cast<DeleteSerialPortFun>(resolve("DeleteSerialPort"));
        m_NewSerialPortk = reinterpret_cast<NewSerialPortkFun>(resolve("NewSerialPortk"));
        m_DeleteSerialPortk = reinterpret_cast<DeleteSerialPortkFun>(resolve("DeleteSerialPortk"));
        if (!m_NewTcpClient || !m_DeleteTcpClient || !m_NewTcpServer || !m_DeleteTcpServer ||
            !m_NewSerialPort || !m_DeleteSerialPort || !m_NewSerialPortk || !m_DeleteSerialPortk)
            return FreeTcpDll();
        return 1;
    }
    int FreeTcpDll()
    {
        if (m_hDll)
        {
#ifdef _WIN32
            ::FreeLibrary(m_hDll);
#else
            dlclose(m_hDll);
#endif
        }
        m_hDll = nullptr;
        m_NewTcpClient = nullptr;
        m_DeleteTcpClient = nullptr;
        m_NewTcpServer = nullptr;
        m_DeleteTcpServer = nullptr;
        m_NewSerialPort = nullptr;
        m_DeleteSerialPort = nullptr;
        m_NewSerialPortk = nullptr;
        m_DeleteSerialPortk = nullptr;
        return 0;
    }

  public:
#ifdef _WIN32
    HMODULE m_hDll = nullptr;
#else
    void *m_hDll = nullptr;
#endif
    NewTcpClientFun m_NewTcpClient = nullptr;
    DeleteTcpClientFun m_DeleteTcpClient = nullptr;
    NewTcpServerFun m_NewTcpServer = nullptr;
    DeleteTcpServerFun m_DeleteTcpServer = nullptr;
    NewSerialPortFun m_NewSerialPort = nullptr;
    DeleteSerialPortFun m_DeleteSerialPort = nullptr;
    NewSerialPortkFun m_NewSerialPortk = nullptr;
    DeleteSerialPortkFun m_DeleteSerialPortk = nullptr;
};

#ifndef LIBNETWORK_EXPORTS
extern "C" inline ITcpClient *NewTcpClient()
{
    return TcpLibrary::instance()->NewTcpClient();
}
extern "C" inline void DeleteTcpClient(ITcpClient *value)
{
    if (value)
        TcpLibrary::instance()->DeleteTcpClient(value);
}
#endif

#ifndef LIBNETWORK_EXPORTS
extern "C" inline ITcpServer *NewTcpServer(int port)
{
    return TcpLibrary::instance()->NewTcpServer(port);
}
extern "C" inline void DeleteTcpServer(ITcpServer *value)
{
    if (value)
        TcpLibrary::instance()->DeleteTcpServer(value);
}
#endif

#ifndef LIBSERIALPORT_EXPORTS
extern "C" inline ISerialPort *NewSerialPort()
{
    return TcpLibrary::instance()->NewSerialPort();
}
extern "C" inline void DeleteSerialPort(ISerialPort *value)
{
    if (value)
        TcpLibrary::instance()->DeleteSerialPort(value);
}
#endif

#ifndef LIBSERIALPORT_EXPORTS
extern "C" inline ISerialPortk *NewSerialPortk()
{
    return TcpLibrary::instance()->NewSerialPortk();
}
extern "C" inline void DeleteSerialPortk(ISerialPortk *value)
{
    if (value)
        TcpLibrary::instance()->DeleteSerialPortk(value);
}
#endif
