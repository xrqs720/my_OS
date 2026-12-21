#pragma once

#include "machine/clock.h"
#include "machine/cpu.h"
#include "machine/disk.h"
#include "machine/memory.h"
#include "memory/memory_manager.h"
#include "process/process_manager.h"
#include "device/device_manager.h"
#include "filesystem/file_manager.h"
#include "system/system_snapshot.h"

#include <string>
#include <vector>

namespace OS {

    class Kernel {
        public:
        void reset();

        // 记录系统事件
        void add_event(const std::string& category,
                   const std::string& message);
        
        bool init();

        // 获取文件管理器。
        File_manager& get_file_manager();

        // 加载可执行文件并创建进程
        int run_file(const std::string& path, int priority);

         // 手动内存拼接
        void compact_memory();

        // 保存进程执行结果。
        bool save_result(const PCB& pcb, int value);

        // 推进一个时钟节拍
        void step();

         // 递归收集磁盘目录信息。
        void collect_directory(const std::string& path,
                           System_snapshot& snapshot);

        // 获取完整系统状态。
        System_snapshot get_snapshot();


        private:
        CPU cpu;
        Clock clock;
        Memory memory;
        Memory_manager memory_manager;
        Process_manager process_manager;
        Device_manager device_manager;
        File_manager file_manager;

        int cur_slick = 0;
        int max_slick = clock.get_time_slice();

        std::vector<Process_result> results;
        std::vector<System_event> events;

        std::string last_instruction;
        int instruction_address = -1;
        int instruction_bytes = 0;
    };

}