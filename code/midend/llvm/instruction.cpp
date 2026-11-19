#pragma once

#include "value.hpp"
#include "instruction.hpp"
#include <stdexcept>

using namespace std;

namespace midend {
    // Instruction::toString()：根据 opcode 输出完整指令。
    // BasicBlock::toString()：输出标签，再逐条调用 Instruction。
    // Function::toString()：输出函数头和基本块。

    string Instruction::ref() const {
        return "%" + name;
    }

    string BasicBlock::ref() const {
        return "%" + name;
    }

    string Function::ref() const {
        return "@" + name;
    }

    string Instruction::toString() const {
        switch (opcode) {
            case Opcode::Add:
            case Opcode::Sub:
            case Opcode::Mul:
            case Opcode::Sdiv:
            case Opcode::Srem:
            case Opcode::Udiv:
            case Opcode::Urem: {
                const char* operation = opcode == Opcode::Add ? "add" :
                                        opcode == Opcode::Sub ? "sub" :
                                        opcode == Opcode::Mul ? "mul" : 
                                        opcode == Opcode::Sdiv ? "sdiv" :
                                        opcode == Opcode::Srem ? "srem" :
                                        opcode == Opcode::Udiv ? "udiv" : "urem";
                return ref() + " = " + operation + " " + type.toString() + " " +
                    operands[0]->ref() + ", " + operands[1]->ref();
            }
            
            case Opcode::IcmpEq:
                return ref() + " = icmp eq " + operands[0]->type.toString() + " " +
                    operands[0]->ref() + ", " + operands[1]->ref();
            case Opcode::Zext:
                return ref() + " = zext " + operands[0]->type.toString() + " " +
                    operands[0]->ref() + " to " + type.toString();
            case Opcode::Trunc:
                return ref() + " = trunc " + operands[0]->type.toString() + " " +
                    operands[0]->ref() + " to " + type.toString();
            case Opcode::Alloca:
                return ref() + " = alloca " + type.toString();
            case Opcode::Load:
                return ref() + " = load " + type.toString() + ", ptr " + operands[0]->ref();
            case Opcode::Ret:
                if (operands.empty()) return "ret void";
                return "ret " + type.toString() + " " + operands[0]->ref();
            case Opcode::Store:
                return "store " + type.toString() + " " + operands[0]->ref() +
                    ", ptr " + operands[1]->ref();
            
        }
        throw std::runtime_error("Unsupported IR opcode");
    }

    string BasicBlock::toString() const {
        string result = name + ":\n";
        for (const auto& instruction : instructions) {
            result += "  " + instruction->toString() + "\n";
        }
        return result;
    }

    string Function::toString() const {
        string result = "define " + returnType.toString() + " " + ref() + "() {\n";
        for (const auto& block : basicBlocks) {
            result += block->toString();
        }
        result += "}\n";
        return result;
    }
}
