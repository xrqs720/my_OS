
#include "machine/cpu.h"
#include <string>
#include <iostream>

namespace OS {
    
    void CPU::reset(){
        cpu_registers = Registers{};
        std::cout<<"构建完成"<<std::endl;
        std::cout<<cpu_registers.dr<<std::endl;
    }

}