/*****************************************************************//**
 * \file tcpserver.h
 * \brief 平台无关的设备接口及函数指针类型。创建、销毁设备时直接包含 TcpPackage.h。
 * \author jiangke
 * \date December 2026
 ***********************************************************************/
#pragma once
#include <cstddef>
#include <string>

#ifndef LIBNETWORK_API
#if defined(_WIN32)
#ifdef LIBNETWORK_EXPORTS
#define LIBNETWORK_API __declspec(dllexport)
#else
#define LIBNETWORK_API
#endif
#else
#define LIBNETWORK_API __attribute__((visibility("default")))
#endif
#endif

#include "tcpserverhandler.h"

class ITcpServer
{

  public:
    virtual int RegisterHandler(ITcpServerHandler *tcpserver_handler) = 0;
    virtual int Start() = 0;
    virtual int AsyncStart() = 0;
    virtual int Stop() = 0;
    virtual int Broadcast(const char *data, size_t size) = 0;
    virtual int AsyncBroadcast(const char *data, size_t size) = 0;
    virtual int GetConnectsCount() = 0;
};

#ifdef __cplusplus
extern "C"
{
#endif

#ifdef LIBNETWORK_EXPORTS
    LIBNETWORK_API ITcpServer *NewTcpServer(int port);
#endif
    typedef ITcpServer *(*NewTcpServerFun)(int port);

#ifdef LIBNETWORK_EXPORTS
    LIBNETWORK_API void DeleteTcpServer(ITcpServer *tcp_server);
#endif
    typedef void (*DeleteTcpServerFun)(ITcpServer *tcp_server);

#ifdef __cplusplus
}
#endif
