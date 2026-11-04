#pragma once

#include "value.hpp"
#include "instruction.hpp"

using namespace std;

namespace midend {
    // Instruction::toString()：根据 opcode 输出完整指令。
    // BasicBlock::toString()：输出标签，再逐条调用 Instruction。
    // Function::toString()：输出函数头和基本块。

    string Instruction::ref() const {
        return "%" + name;
    }

    string Instruction::toString() const {
        string result = ref() + " = ";
        switch (opcode) {
            case Opcode::Add:
                result += "add ";
                break;
            case Opcode::Sub:
                result += "sub ";
                break;
            case Opcode::Mul:
                result += "mul ";
                break;
            case Opcode::Div:
                result += "div ";
                break;
            case Opcode::Globle:
                result += "globle ";
                break;
            case Opcode::Alloca:
                result += "alloca ";
                break;
            case Opcode::Load:
                result += "load ";
                break;
            case Opcode::Store:
                result += "store ";
                break;
            case Opcode::Ret:
                result += "ret ";
                break;
            case Opcode::Br:
                result += "br ";
                break;
            case Opcode::Call:
                result += "call ";
                break;
        }
        return result;
    }
}