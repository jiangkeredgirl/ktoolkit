/*****************************************************************//**
 * \file serialportk.h
 * \brief 平台无关的设备接口及函数指针类型。创建、销毁设备时直接包含 TcpPackage.h。
 * \author jiangke
 * \date December 2026
 ***********************************************************************/
#pragma once
#include <cstddef>
#include <string>
#include <functional>
#include <vector>
using std::string;

#ifndef LIBSERIALPORT_API
#if defined(_WIN32)
#ifdef LIBSERIALPORT_EXPORTS
#define LIBSERIALPORT_API __declspec(dllexport)
#else
#define LIBSERIALPORT_API
#endif
#else
#define LIBSERIALPORT_API __attribute__((visibility("default")))
#endif
#endif

using any_type = std::string; // 串口名类型，如 "COM3" 或 "/dev/ttyUSB0"
// 回调函数类型定义
using ReadBytesFunction = std::function<void(const std::vector<std::byte> &readed_bytes)>;
using ReadHexStrFunction = std::function<void(const std::string &readed_hexs)>;
using SerialErrorFunction = std::function<void(int errorcode, const std::string &errormsg)>;

class ISerialPortk
{
  public:
    virtual int RegisterHandler(ReadBytesFunction read_byte_callback, ReadHexStrFunction read_hex_callback,
                                SerialErrorFunction error_callback) = 0;
    virtual int Connect(const any_type &port) = 0;
    virtual int Disconnect() = 0;
    virtual int WriteHexStr(const string &wirte_hexstr) = 0;
    virtual int WriteHexStr(const string &wirte_hexstr, string &read_hexstr, int timeout_msec = 1000) = 0;
    virtual ~ISerialPortk() = default;
};

#ifdef __cplusplus
extern "C"
{
#endif

#ifdef LIBSERIALPORT_EXPORTS
    LIBSERIALPORT_API ISerialPortk *NewSerialPortk(void);
#endif
    typedef ISerialPortk *(*NewSerialPortkFun)(void);

#ifdef LIBSERIALPORT_EXPORTS
    LIBSERIALPORT_API void DeleteSerialPortk(ISerialPortk *serial_port);
#endif
    typedef void (*DeleteSerialPortkFun)(ISerialPortk *serial_port);

#ifdef __cplusplus
}
#endif
