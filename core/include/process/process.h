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

    // 进程控制块
    struct PCB {
        int pid = -1;
        int uid = 0;
        Processstate state = Processstate::ready;
        int priority = 0;
        std::string name;
        Registers context;
    };

}