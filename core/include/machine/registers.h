#pragma once

#include <string>

namespace OS {

    // 寄存器
    struct Registers {
        int pc = 0;
        std::string ir;
        int dr = 0;
        unsigned int psw = 0;
    };

}