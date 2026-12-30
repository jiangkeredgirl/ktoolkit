/*********************************************************************
 * \file   kfile.h
 * \brief  文件相关函数
 *
 * \author jiang
 * \date   2023.06.01
 *********************************************************************/
#pragma once

#include <string>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <algorithm>
#include <sstream>
#include <list>
#include <set>
#include "codeformat.h"
using namespace std;
namespace fs = std::filesystem;


struct KFile
{
	string file_name;       //< 文件名 "file.txt"
	string relative_path;	//< 文件相对路径 "D:\file.txt"
	string absolute_path;   //< 文件绝对路径 ".\file.txt"
	string file_stem;       //< 文件名不带后缀 "file"
	string file_exten;      //< 文件扩展名 ".txt" 
	string parent_path;     //< 上级目录
	bool is_directory;      //< 是否是文件夹
	int64_t file_size;      //< 文件大小 单位 字节

	explicit KFile()
	{

	}
	explicit KFile(const char* file_path)
	{
		std::filesystem::path fs_path(utf8tolocal(file_path));
		FileParse(fs_path);
		if (isutf8(file_path))
		{
			UTF8();
		}
	}
	explicit KFile(const string& file_path)
	{
		std::filesystem::path fs_path(utf8tolocal(file_path));
		FileParse(fs_path);
		if (isutf8(file_path))
		{
			UTF8();
		}
	}
	explicit KFile(const std::filesystem::path& fs_path)
	{
		FileParse(fs_path);
	}

public:
	void FileParse(const std::filesystem::path& fs_path)
	{
		file_name     = fs_path.filename().string();
		relative_path = fs_path.relative_path().string();
		absolute_path = std::filesystem::absolute(fs_path).string();
		file_stem     = fs_path.stem().string();
		file_exten    = fs_path.extension().string();
		parent_path   = fs_path.parent_path().string();
		is_directory  = std::filesystem::is_directory(fs_path);
		std::error_code ec;
		file_size = std::filesystem::file_size(fs_path, ec);
		if (ec)
		{
			std::cerr << __FILE__ << " " << __LINE__ << " " << "file path:" << fs_path << " : " << ec.message() << endl;
		}
		else
		{
#if 1
			std::cout << __FILE__ << " " << __LINE__ << " " << "file path:" << fs_path << " size = " << HumanReadable{ std::uintmax_t(file_size) } << endl;
			std::cout << __FILE__ << " " << __LINE__ << " " << "file_name:" << file_name << endl;
			std::cout << __FILE__ << " " << __LINE__ << " " << "relative_path:" << relative_path << endl;
			std::cout << __FILE__ << " " << __LINE__ << " " << "absolute_path:" << absolute_path << endl;
			std::cout << __FILE__ << " " << __LINE__ << " " << "parent_path:" << parent_path << endl;
#endif
		}		
	}
	void UTF8()
	{
		file_name     = localtoutf8(file_name);
		relative_path = localtoutf8(relative_path);
		absolute_path = localtoutf8(absolute_path);
		file_stem     = localtoutf8(file_stem);
		file_exten    = localtoutf8(file_exten);
		parent_path   = localtoutf8(parent_path);
	}
public:
	struct HumanReadable
	{
		std::uintmax_t size{};
	private: friend
		std::ostream& operator<<(std::ostream& os, HumanReadable hr)
	{
		int i{};
		double mantissa = hr.size;
		for (; mantissa >= 1024.; mantissa /= 1024., ++i) {}
		mantissa = std::ceil(mantissa * 10.) / 10.;
		os << mantissa << "BKMGTPE"[i];
		return i == 0 ? os : os << "B (" << hr.size << ')';
	}
	};
public:
	inline static int CreateDirByFile(const string& file_path)
	{
		int error_code = 1;
		std::filesystem::path fs_path = utf8tolocal(file_path);
		do
		{
			std::error_code ec;
            auto size = std::filesystem::file_size(fs_path, ec);
            if (ec)
            {
                std::cerr << "Error getting file size: " << ec.message() << "\n";
                std::cerr << __FILE__ << " " << __LINE__ << " " << "file path:" << fs_path << " : " << ec.message() << endl;
                break;
            }
            std::cout << "File size: " << size << " bytes\n";

			//fs_path.parent_path()会返回文件路径中的文件夹路径。
			//std::error_code ec;
			if (fs_path.parent_path().empty())
			{
				std::cerr << __FILE__ << " " << __LINE__ << " " << "file path:" << fs_path << " parent_path is null " << endl;
				break;
			}
            bool is_created = std::filesystem::create_directories(fs_path.parent_path(), ec);
            if (ec)
            {
                std::cerr << __FILE__ << " " << __LINE__ << " " << "create error file path:" << fs_path << " : " << ec.message() << endl;
                break;
            }
            if (!is_created)
            {
                error_code = 0;
                std::cout << __FILE__ << " " << __LINE__ << " " << "have exist file path:" << fs_path << " : " << ec.message() << endl;
            }
            else
            {
                error_code = 0;
                std::cout << __FILE__ << " " << __LINE__ << " " << "create success file path:" << fs_path << " success created" << endl;
            }

        } while (0);
		return error_code;
	}
	inline static int CreateDir(const string& dir_path)
	{
		int error_code = 1;
		std::filesystem::path fs_path = utf8tolocal(dir_path);
		std::error_code ec;
		std::filesystem::create_directories(fs_path, ec);
		if (ec)
		{
			std::cerr << __FILE__ << " " << __LINE__ << " " << "file path:" << fs_path << " : " << ec.message() << endl;
		}
		else
		{
			error_code = 0;
#if 1
			std::cout << __FILE__ << " " << __LINE__ << " " << "file path:" << fs_path << " success created" << endl;
#endif
		}
		return error_code;
	}
	inline static int CreateFileCover(const string& file_path)
	{
		int error_code = 0;
		std::filesystem::path fs_path = utf8tolocal(file_path);
		error_code = CreateDirByFile(file_path);
		if (error_code == 0)
		{
			ofstream file(fs_path, std::ios::out | std::ios::trunc);
			if (!file.is_open())
			{
				error_code = 1;
			}
		}
		return error_code;
	}
	inline static int CreateFileAppend(const string& file_path)
	{
		int error_code = 0;
		std::filesystem::path fs_path = utf8tolocal(file_path);
		error_code = CreateDirByFile(file_path);
		if (error_code == 0)
		{
			ofstream file(fs_path, std::ios::out | std::ios::app);
			if (!file.is_open())
			{
				error_code = 1;
			}
		}
		return error_code;
	}
	inline static int DelDir(const string& dir_path)
	{
		int error_code = 1;
		std::filesystem::path fs_path = utf8tolocal(dir_path);
		std::uintmax_t deleted_number = std::filesystem::remove_all(fs_path);
		if (deleted_number > 0)
		{
			error_code = 0;
		}
		return error_code;
	}
	inline static int DelFile(const string& file_path)
	{
		int error_code = 1;
		std::filesystem::path fs_path = utf8tolocal(file_path);
		bool is_deleted = std::filesystem::remove(fs_path);
		if (is_deleted)
		{
			error_code = 0;
		}
		return error_code;
	}
	inline static bool IsDirectory(const string& dir_path)
	{
		std::filesystem::path fs_path = utf8tolocal(dir_path);
		return std::filesystem::is_directory(fs_path);
	}
	inline static bool IsExist(const string& file_path)
	{
		std::filesystem::path fs_path = utf8tolocal(file_path);
		return std::filesystem::exists(fs_path);
	}
	inline static int ReadFile(const string& filename, string& file_content)
	{
		// 标准库实现，替代 fopen_s/_fseeki64/_ftelli64；以二进制方式读取完整内容
		std::ifstream file(filename, std::ios::binary);
		if (!file.is_open())
		{
			return -1;
		}
		std::ostringstream ss;
		ss << file.rdbuf();
		if (file.bad())
		{
			return -1;
		}
		file_content = ss.str();
		return 0;
	}
	inline static int WriteFile(const string& filename, const string& file_content)
	{
		return WriteFileImpl(filename, file_content, std::ios::binary | std::ios::out | std::ios::trunc);
	}
	inline static int WriteFileAppend(const string& filename, const string& file_content)
	{
		return WriteFileImpl(filename, file_content, std::ios::binary | std::ios::out | std::ios::app);
	}
	inline static int WriteFileImpl(const string& filename, const string& file_content, std::ios::openmode mode)
	{
		// 标准库实现，替代 fopen_s/fwrite
		std::ofstream file(filename, mode);
		if (!file.is_open())
		{
			return -1;
		}
		file.write(file_content.data(), static_cast<std::streamsize>(file_content.size()));
		file.flush();
		return file.good() ? 0 : -1;
	}
	inline static int PathIsExist(const string& path)
	{
		// 替代 _access(path, 0)
		std::error_code ec;
		return std::filesystem::exists(std::filesystem::path(path), ec) ? 1 : 0;  ///< 1: exist
	}
	inline static string GetFileName(const string& path_name)
	{
		string file_name(path_name);
		string::size_type pos = file_name.find_last_of("\\/");
		if (pos != string::npos)
		{
			file_name = file_name.substr(pos + 1);
		}
		return file_name;
	}
	inline static string GetDirectoryName(const string& path_name)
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
	inline static string GetWorkPath()
	{
		// 替代 _getcwd
		std::error_code ec;
		return std::filesystem::current_path(ec).string();
	}
	inline static string GetProgramPath()
	{
		// 标准库没有获取可执行文件路径的接口，按平台取 CRT/procfs 信息
		string fullpath;
#ifdef _WIN32
		// 注意：_get_wpgmptr/_get_pgmptr 在对应全局指针为空时会触发 CRT 无效参数处理(直接崩溃)，
		// 普通 main() 程序中 _wpgmptr 为空，wmain() 程序中 _pgmptr 为空，必须先判断。
#pragma warning(push)
#pragma warning(disable:4996)
		const bool has_wide = (_wpgmptr != nullptr);
		const bool has_narrow = (_pgmptr != nullptr);
#pragma warning(pop)
		if (has_wide)
		{
			wchar_t* wpath = nullptr;
			if (_get_wpgmptr(&wpath) == 0 && wpath != nullptr)
			{
				fullpath = WstringToString(wpath);
			}
		}
		else if (has_narrow)
		{
			char* path = nullptr;
			if (_get_pgmptr(&path) == 0 && path != nullptr)
			{
				fullpath = path;
			}
		}
#else
		std::error_code ec;
		fullpath = std::filesystem::read_symlink("/proc/self/exe", ec).string();
#endif
		return fullpath;
	}

	inline static string CheckPathNameDuplicate(const string& path_name)
	{
		string new_path_name = path_name;
		int index = 0;
		while (KFile::IsExist(new_path_name))
		{
			++index;
			KFile kfile(path_name);
			new_path_name = kfile.parent_path + "\\" + kfile.file_stem + "_" + to_string(index) + kfile.file_exten;
		}
		return new_path_name;
	}
	inline static string CheckFileNameDuplicate(const string& file_name, const set<string> file_names)
	{
		string new_file_name = file_name;
		int index = 0;
		while (file_names.count(new_file_name))
		{
			++index;
			KFile kfile(file_name);
			new_file_name = kfile.file_stem + "_" + to_string(index) + kfile.file_exten;
		}
		return new_file_name;
	}
	inline static string CheckNameDuplicate(const string& name, const set<string> names)
	{
		string new_name = name;
		int index = 0;
		while (names.count(new_name))
		{
			++index;
			new_name = name + "_" + to_string(index);
		}
		return new_name;
    }

    inline static bool iSValidFolderPath(const std::string& folder_path)
    {
        if(folder_path.empty())
        {
            return false;
        }
        if (contains_illegal_windows_chars(folder_path))
        {
            std::cerr << "包含非法字符，不能用于文件/文件夹名。" << std::endl;
            return false;
        }
        // 检查最后一个字符和第一个字符是否是'.' ' '
        if (folder_path.back() == '.'
            || folder_path.back() == ' '
            || folder_path.front() == '.'
            || folder_path.front() == ' '
            )
        {
            return false;
        }

        try
        {
            fs::path path(utf8tolocal(folder_path));

            // 检查父目录是否存在（如果需要的话）
            if (path.has_parent_path() && !fs::exists(path.parent_path())) {
                std::cerr << "上级目录不存在" << std::endl;
                return false;
            }

            // 尝试创建目录（临时测试）
            if (!fs::exists(path)) {
                bool created = fs::create_directory(path);
                if (created) {
                    fs::remove(path);  // 清理测试用目录
                    return true;
                } else {
                    return false;
                }
            } else {
                // 已存在，不能重复创建
                return false;
            }
        } catch (const fs::filesystem_error& e) {
            std::cerr << "路径异常：" << e.what() << std::endl;
            return false;
        }
    }

    inline static bool is_valid_folder_path(const std::string& folder_path) {
        if (contains_illegal_windows_chars(folder_path)) {
            std::cerr << "包含非法字符，不能用于文件/文件夹名。" << std::endl;
            return false;
        }

        try {
            fs::path path(folder_path);
            if (!fs::exists(path)) {
                fs::create_directory(path);
                fs::remove(path);  // 清理临时创建
            }
            return true;
        } catch (const fs::filesystem_error& e) {
            std::cerr << "文件系统异常: " << e.what() << std::endl;
            return false;
        }
    }

    inline static bool is_valid_windows_folder_name(const std::string& name) {
        // 空名称非法
        if (name.empty() || name.length() > 255)
            return false;

        // 结尾不能是空格或句点
        if (name.back() == ' ' || name.back() == '.')
            return false;

        // 开头不能是空格或句点
        if (name.front() == ' ' || name.front() == '.')
            return false;

        // 不允许的字符
        const std::string invalid_chars = "\\/:*?\"<>| \r\n";
        if (name.find_first_of(invalid_chars) != std::string::npos)
            return false;

        // 保留名称（不区分大小写）
        std::string upper_name = name;
        std::transform(upper_name.begin(), upper_name.end(), upper_name.begin(), ::toupper);
        static const std::regex reserved_regex(R"(^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])$)");
        if (std::regex_match(upper_name, reserved_regex))
            return false;

        return true;
    }

    inline static bool contains_illegal_windows_chars(const std::string& path) {
        const std::string illegal = "\\/:*?\"<>| \r\n";
        return path.find_first_of(illegal) != std::string::npos;
    }

};

struct KDirectory : public KFile
{
	list<KFile> sub_files;      //< 子文件 
	list<KDirectory> sub_dirs;  //< 子文件夹 
	inline static int FindFiles(const string& root_path, KDirectory& dir)
	{
		do
		{
			if (root_path.empty() || root_path == (".") || root_path == (".."))
			{
				break;
			}
			if (!std::filesystem::exists(root_path))
			{
				break;
			}
			std::filesystem::path fs_path = utf8tolocal(root_path);
			std::cout << __FILE__ << " " << __LINE__ << " " << "file path:" << fs_path << endl;
			
			KFile file(fs_path);
			dir.file_name     = file.file_name;
			dir.relative_path = file.relative_path;
			dir.absolute_path = file.absolute_path;
			dir.file_stem     = file.file_stem;
			dir.file_exten    = file.file_exten;
			dir.parent_path   = file.parent_path;
			dir.is_directory  = file.is_directory;
			dir.file_size     = file.file_size;
			if (isutf8(root_path))
			{
				file.UTF8();
			}
			
			for (auto& itr : std::filesystem::directory_iterator(fs_path))
			{
				if (itr.is_directory())
				{
					KDirectory sub_dirs;	
					string sub_root_path = itr.path().string();
					if (isutf8(root_path))
					{
						sub_root_path = localtoutf8(sub_root_path);
					}
					FindFiles(sub_root_path, sub_dirs);
					dir.sub_dirs.push_back(sub_dirs);
				}
				else if (itr.is_regular_file())
				{
					KFile file(itr.path());
					if (isutf8(root_path))
					{
						file.UTF8();
					}
					dir.sub_files.push_back(file);
				}
			}
		} while (false);
		return 0;
	}
	inline static int FindOnlyFiles(const string& root_path, list<KFile>& files)
	{
		std::filesystem::path fs_path = utf8tolocal(root_path);
		std::cout << __FILE__ << " " << __LINE__ << " " << "file path:" << fs_path << endl;
		
		for (auto const& dir_entry : std::filesystem::recursive_directory_iterator(fs_path, std::filesystem::directory_options::skip_permission_denied))
		{
			if (dir_entry.is_regular_file())
			{
				KFile file;
				file.file_name     = dir_entry.path().filename().string();
				file.relative_path = dir_entry.path().string();
				file.absolute_path = std::filesystem::absolute(dir_entry.path()).string();
				file.file_stem     = dir_entry.path().stem().string();
				file.file_exten    = dir_entry.path().extension().string();
				file.parent_path   = dir_entry.path().parent_path().string();
				file.file_size     = std::filesystem::file_size(dir_entry.path());
				file.is_directory  = std::filesystem::is_directory(dir_entry.path());			
				if (isutf8(root_path))
				{
					file.UTF8();
				}		
				files.push_back(file);
			}
		}
		return 0;
	}
};

