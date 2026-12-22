cmake_minimum_required(VERSION 3.19)
project(my_OS LANGUAGES CXX)

# 读取 core/CMakeLists.txt，在其中定义后端库 os_core。
add_subdirectory(core)

# 用测试入口构建 cpu_t，并连接后端实现；当前先验证 CPU。
add_executable(cpu_t tests/cpu_t.cpp)
target_link_libraries(cpu_t PRIVATE os_core)

add_executable(clock_t tests/clock_t.cpp)
target_link_libraries(clock_t PRIVATE os_core)

# 将现有验证程序登记给 CTest，检查它能否正常运行退出。
include(CTest)
if(BUILD_TESTING)
    add_test(NAME cpu_t COMMAND cpu_t)
endif()

# Qt 前后端联合构建；默认仍可独立验证后端。
option(OS_BUILD_GUI "Build the Qt simulator" OFF)
if(OS_BUILD_GUI)
    add_subdirectory(os_gui)
endif()
