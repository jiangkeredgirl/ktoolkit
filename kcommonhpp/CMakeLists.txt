# 保留原有 add_subdirectory 用法，禁止将示例和测试的 .cpp 注入调用方。
target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
