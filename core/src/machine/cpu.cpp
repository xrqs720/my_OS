
#include "machine/cpu.h"

#include <string>

#include <iostream>

namespace OS {
    
    void CPU::reset(){
        cpu_registers = Registers{};
        std::cout<<"finished"<<std::endl;
        std::cout<<cpu_registers.dr<<std::endl;
    }

    void CPU::load_registers(Registers &contest) {
        cpu_registers = contest;
    }

    Registers CPU::save_registers() {
        return cpu_registers;
    }

    std::string CPU::fetch(const Memory& memory, int start, int length){
        int pc = cpu_registers.pc;
        std::string text = "";
        while(pc < length){
            char ch = memory.read(start + pc);
            pc++;

            // 处理特殊空白字符
            if (ch == ' ' || ch == '\t' ||
                ch == '\r' || ch == '\n') {
                continue;
            }

            text += ch;

            if(ch == ';'){
                cpu_registers.pc = pc;
                return text;
            }

        }
        return text;
    }

    void CPU::trans_ins(std::string text){
        Instruction instruction;
        instruction = instruction.parse(text);
        cpu_registers.ir = instruction;
    }

    void CPU::run(){
        const Instruction& instruction = cpu_registers.ir;

        switch (instruction.opcode) {
            case Opcode::assign:
                cpu_registers.dr = instruction.operand;
                break;

            case Opcode::increment:
                cpu_registers.dr++;
                break;

            case Opcode::decrement:
                cpu_registers.dr--;
                break;

            case Opcode::gob:
                cpu_registers.pc = 0;
                break;

            case Opcode::io:
                cpu_registers.psw |= 0b0010;
                break;

            case Opcode::end_:
                cpu_registers.psw |= 0b0001;
                break;
        }
    }


}
