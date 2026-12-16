#pragma once

#include <string>
#include "machine/registers.h"

namespace OS {

    //进程状态
    enum class Processstate {
        ready,
        running,
        blocked
    };

    enum class Block_reason {
        none,
        wait_device,
        wait_control,
        io
    };

    // 进程控制块
    struct PCB {
        int pid = -1;
        int uid = 0;
        Processstate state = Processstate::ready;
        Block_reason reason = Block_reason::none;
        int priority = 0;
        std::string name;
        Registers context;

        int memory_start = -1;
        int memory_size = 0;
        std::string source_path;

        int wait_time = 0;
        int executed_time = 0;
    };

}