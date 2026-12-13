#pragma once

#include "machine/instruction.h"

#include <string>

namespace OS {

    // 寄存器
    struct Registers {
        // 程序计数器：下一条指令位置
        int pc = 0;
        
        // 指令寄存器
        // std::string ir;
        Instruction ir{};

        // 数据寄存器
        int dr = 0;

        // 程序状态字
        unsigned int psw = 0;
    };

}