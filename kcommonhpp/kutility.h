#pragma once

#ifdef _MSC_VER
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#pragma warning(disable:4996)
#endif

#include "cstandard.h"
#include "codeformat.h"
#include "ktime.h"
#include "kfile.h"

namespace kk
{
	class  Utility
	{
	public:
		typedef struct _TVerionInfo
		{
			int version1;                ///< 主版本号，初始值0，重大结构调整(例如重构) 值增1
			int version2;                ///< 次版本号，初始值0，接口改变(例如增加接口) 值增1
			int version3;                ///< 末版本号，初始值0，bug修复(例如修改bug接口不变) 值增1
			int number;                  ///< 总版本号，初始值0，每次版本发布 值增1
			int type;                    ///< 正式版0， 试用版1 正式版 调试版2
										 //int year;                    ///< 发布时间年
										 //int month;                   ///< 发布时间月
										 //int day;                     ///< 发布时间日
			string build_pc_name;       ///< 编译电脑名
			string build_pc_user_name;  ///< 编译电脑用户名
			string build_datetime;      ///< 编译日期时间
			string file_name;
			string author_name;
			_TVerionInfo()
			{
				version1 = 0;
				version2 = 0;
				version3 = 0;
				number = 0;
				type = 0;
				//year     = 0;
				//month    = 0;
				//day      = 0;
			}
		}TVerionInfo;

	public:
		/// wstring -> 本地多字节编码，使用标准 codecvt，不修改全局 locale
		static string WstringToString(const wstring& ws)
		{
			return ::WstringToString(ws);
		}
		/// 本地多字节编码 -> wstring
		static wstring StringToWstring(const string& s)
		{
			return ::StringToWstring(s);
		}
		static tstring StrToTStr(const string& str)
		{
#ifdef UNICODE
			return StringToWstring(str);
#else
			return str;
#endif // !UNICODE
		}
		static string TStrToStr(const tstring& tstr)
		{
#ifdef UNICODE
			return WstringToString(tstr);
#else
			return tstr;
#endif // !UNICODE
		}
		static string GetFileName(const string& path_name)
		{
			string file_name(path_name);
			string::size_type pos = file_name.find_last_of("\\/");
			if (pos != string::npos)
			{
				file_name = file_name.substr(pos + 1);
			}
			return file_name;
		}
		static string GetDirectoryName(const string& path_name)
		{
			string directoy_name(path_name);
			string::size_type pos = directoy_name.find_last_of(("\\/"));
			if (pos != string::npos)
			{
				directoy_name = directoy_name.substr(0, pos + 1);
			}
			else
			{
				directoy_name += ('\\');
			}
			return directoy_name;
		}
		static string GetWorkPath()
		{
			return KFile::GetWorkPath();
		}
		static string GetProgramPath()
		{
			return KFile::GetProgramPath();
		}
		static int64_t GetDateTime()
		{
			return static_cast<int64_t>(std::time(nullptr));
		}
		static string GetDateTimeStr(int64_t t)
		{
			std::time_t tt = static_cast<std::time_t>(t);
			std::tm* today = localtime_safe(&tt);
			if (today == nullptr)
			{
				return string();
			}
			char str_date[64] = { 0 };
			std::strftime(str_date, sizeof(str_date), ("%Y-%m-%d_%H-%M-%S"), today);
			return str_date;
		}
		static int64_t GetDateTime(const string& strDateTime)
		{
			std::tm dateTime = {};
			std::istringstream ss(strDateTime);
			ss >> std::get_time(&dateTime, "%Y-%m-%d_%H-%M-%S");
			dateTime.tm_isdst = -1;
			return static_cast<int64_t>(std::mktime(&dateTime));
		}
		static string GetDateStr()
		{
			std::time_t t = std::time(nullptr);
			std::tm* today = localtime_safe(&t);
			if (today == nullptr)
			{
				return string();
			}
			char str_date[64] = { 0 };
			std::strftime(str_date, sizeof(str_date), ("%Y-%m-%d"), today);
			return str_date;
		}
		static string GetLogDateTimeStr()
		{
			int64_t t = GetDateTime();
			return GetDateTimeStr(t) + "_" + to_string(t);
		}
		/// 程序运行时间(毫秒)。
		/// 原实现用 clock()，它在 Linux 上返回的是 CPU 时间且单位不是毫秒，改用 steady_clock。
		static int64_t GetRunTime()
		{
			static const auto start = std::chrono::steady_clock::now();
			return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
		}
		static string GetRunTimeStr(int64_t runtime)  ///< h:%d:m:%d:s:%d:ms:%d
		{
			int h = static_cast<int>((runtime) / (1000 * 3600));
			int m = static_cast<int>(((runtime) % (1000 * 3600)) / (1000 * 60));
			int s = static_cast<int>((((runtime) % (1000 * 3600)) % (1000 * 60)) / 1000);
			int ms = static_cast<int>((((runtime) % (1000 * 3600)) % (1000 * 60)) % 1000);
			char str_time[128] = { 0 };
			std::snprintf(str_time, sizeof(str_time), ("%dh:%dm:%ds:%dms"), h, m, s, ms);
			return str_time;
		}
		static int64_t GetRunTime(const string& strRunTime)  ///< h:%d:m:%d:s:%d:ms:%d
		{
			int64_t runtime = 0;
			int h = 0;
			int m = 0;
			int s = 0;
			int ms = 0;
			std::sscanf(strRunTime.c_str(), "%dh:%dm:%ds:%dms", &h, &m, &s, &ms);
			runtime += static_cast<int64_t>(h) * (1000 * 3600);
			runtime += static_cast<int64_t>(m) * (1000 * 60);
			runtime += static_cast<int64_t>(s) * 1000;
			runtime += ms;
			return runtime;
		}
		static int ReadFile(const string& filename, string& file_content)
		{
			return KFile::ReadFile(filename, file_content);
		}
		static int WriteFile(const string& filename, const string& file_content)
		{
			return KFile::WriteFile(filename, file_content);
		}
		/// 递归创建目录，成功(或已存在)返回 0，失败返回 -1。替代 _access/_mkdir
		static int CreateDir(const string& path)
		{
			std::error_code ec;
			std::filesystem::path fs_path(path);
			if (std::filesystem::exists(fs_path, ec))
			{
				return 0;
			}
			std::filesystem::create_directories(fs_path, ec);
			return ec ? -1 : 0;
		}
		/// 递归删除目录，成功返回 0，失败或不存在返回 -1。替代 _findfirst64/_rmdir
		static int DeleteDir(const string& path)
		{
			std::error_code ec;
			std::filesystem::path fs_path(path);
			if (!std::filesystem::exists(fs_path, ec))
			{
				return -1;
			}
			std::filesystem::remove_all(fs_path, ec);
			return ec ? -1 : 0;
		}
		static int PathIsExist(const string& path)
		{
			return KFile::PathIsExist(path);
		}

	};
}
