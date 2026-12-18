#pragma once

#include<string>

namespace OS {

    enum class Opcode {
        assign,     // 赋值
        increment,  // 自增
        decrement,  // 自减
        gob,        // 跳转开头
        io,         // 设备请求
        end_,       // 结束
    };


    struct Instruction {
        Opcode opcode;
        int operand = 0;        // 操作数（在设备管理中是操作时间） 
        char device_type = 0;   // 设备类型

        static Instruction parse(std::string &text);
        
    };


    
} // namespace O 


