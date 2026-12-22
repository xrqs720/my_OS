# 将已有实现编译成后端静态库；后续逐步加入其他模块的 .cpp。
add_library(os_core STATIC
    src/machine/cpu.cpp
    src/machine/clock.cpp
    src/machine/instruction.cpp
    src/machine/disk.cpp
    src/filesystem/fat_table.cpp
    src/filesystem/file_manager.cpp
    src/memory/memory_manager.cpp
    src/memory/memory.cpp
    src/process/process_manager.cpp
    src/system/kernel.cpp
    src/system/command_interpreter.cpp
    src/device/device_manager.cpp
)

# PUBLIC：使用 os_core 的程序也能获得这个头文件搜索目录。
target_include_directories(os_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(os_core PUBLIC cxx_std_17)
