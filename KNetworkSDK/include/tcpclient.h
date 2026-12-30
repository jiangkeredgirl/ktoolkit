/*****************************************************************//**
 * \file tcpclient.h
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

#include "tcpclienthandler.h"

class ITcpClient
{

  public:
    virtual int RegisterHandler(ITcpClientHandler *tcpclient_handler) = 0;
    virtual int TcpConnect(const string &ip = "127.0.0.1", int port = 1000) = 0;
    virtual int AsyncTcpConnect(const string &ip = "127.0.0.1", int port = 1000) = 0;
    virtual int TcpDisconnect() = 0;
    virtual int TcpWrite(const char *data, size_t size) = 0;
    virtual int AsyncTcpWrite(const char *data, size_t size) = 0;
    virtual int GetLocalIPandPort(string &ip, int &port) = 0;
    virtual int GetRemoteIPandPort(string &ip, int &port) = 0;
};

#ifdef __cplusplus
extern "C"
{
#endif

#ifdef LIBNETWORK_EXPORTS
    LIBNETWORK_API ITcpClient *NewTcpClient(void);
#endif
    typedef ITcpClient *(*NewTcpClientFun)(void);

#ifdef LIBNETWORK_EXPORTS
    LIBNETWORK_API void DeleteTcpClient(ITcpClient *tcp_client);
#endif
    typedef void (*DeleteTcpClientFun)(ITcpClient *tcp_client);

#ifdef __cplusplus
}
#endif
