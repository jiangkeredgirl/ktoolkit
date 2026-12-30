cmake_minimum_required(VERSION 3.24)
project(KToolkit LANGUAGES CXX)

# 独立构建默认验证头文件和调用方，嵌入其他工程时不自动添加测试。
option(KTOOLKIT_CHECK_HEADERS "Compile first-party headers and test linking" ${PROJECT_IS_TOP_LEVEL})
if(KTOOLKIT_CHECK_HEADERS)
    enable_testing()
    add_subdirectory(tests)
endif()
