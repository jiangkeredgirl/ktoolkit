cmake_minimum_required(VERSION 3.24)
project(KToolkit LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/GsPlatform.cmake")

# 可选的 IDE / 测试入口。使用方只需要头文件目录，不生成或链接工具库。
option(KTOOLKIT_CHECK_HEADERS "Compile each first-party header separately and test linking" OFF)
if(KTOOLKIT_CHECK_HEADERS)
    enable_testing()
    add_subdirectory(tests)
endif()
