#pragma once

#include "machine/registers.h"

#include "machine/instruction.h"

#include "machine/memory.h"

#include <string>

namespace OS {

    class CPU {

        public:
        void reset();

        // 将进程寄存器放入cpu
        void load_registers(Registers &contest);

        // 将cpu寄存器存入进程
        Registers save_registers();

        // 取指令
        // void fetch(Instruction &instruction);
        std::string fetch(const Memory& memory, int start, int length);

        // 翻译指令
        void trans_ins(std::string text);

        // 执行指令
        void run();
        
        private:
        Registers cpu_registers;
        
    };

}
