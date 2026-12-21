#pragma once

#include "process/process.h"
#include "memory/memory_partition.h"
#include "device/device_manager.h"
#include "filesystem/file_manager.h"

#include <vector>
#include <string>

namespace OS {

    struct Process_result {
        int tick;                // 结束时间
        int pid;                 // 进程编号
        std::string source_path; // 程序路径
        int value;               // 执行结果
    };

    struct System_event {
        int tick;                 // 事件发生时间
        std::string category;     // 事件类型
        std::string message;      // 事件内容
    };

    struct File_state {
        std::string path;       // 完整路径
        Directory_entry entry; // 目录项
    };

    struct System_snapshot{
        // CPU
        int tick = 0;
        int time_slice = 0;
        int remaining_slice = 0;
        Registers registers;
        std::string last_instruction;
        int instruction_address = -1;
        int instruction_bytes = 0;

        // 进程状态（队列中存放PCB下标）。
        int running_slot = -1;
        std::vector<PCB> pcb_table;
        std::vector<int> ready_slots;
        std::vector<int> blocked_slots;
        std::vector<int> free_slots;

        // 内存状态。
        int memory_size = Config::memory_size;
        std::vector<MemoryPartition> free_partitions;

        // 设备状态。
        std::vector<Device> devices;
        std::vector<Controller> controllers;
        std::vector<Device_request> active_requests;
        std::vector<Device_request> waiting_device;
        std::vector<Device_request> waiting_controller;

        // 文件系统状态。
        std::vector<char> fat_tables[2];
        std::vector<File_state> files;
        std::vector<Open_file> open_files;
        std::string current_directory;

        // 执行记录。
        std::vector<Process_result> results;
        std::vector<System_event> events;
    };


} // namespace OS
