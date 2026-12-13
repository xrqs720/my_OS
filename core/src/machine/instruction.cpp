#include "machine/instruction.h"

namespace OS {

    Instruction Instruction::parse(std::string &text)
    {
        if (text == "x++;") {
            return {Opcode::increment, 0};
        }

        if (text == "x--;") {
            return {Opcode::decrement, 0};
        }

        if (text == "end.;") {
            return {Opcode::end_, 0};
        }

        if (text == "gob;") {
            return {Opcode::gob, 0};
        }

        if (text.size() == 4 && text[0] == '!') {
            return {
                Opcode::io, text[2] - '0', text[1]
            };
        }

        // 赋值前端界面里面好像并没有给用户写代码的地方，也没有运行新进程的功能
        const std::string number = text.substr(2, text.size() - 3);

        return {Opcode::assign, std::stoi(number)};
    }

}