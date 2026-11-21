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
                return ref() + " = load " + type.toString() + ", " + type.toString() + "* " + operands[0]->ref();
            case Opcode::Ret:
                if (operands.empty()) return "ret void";
                return "ret " + type.toString() + " " + operands[0]->ref();
            case Opcode::Store:
                return "store " + type.toString() + " " + operands[0]->ref() +
                    ", " + type.toString() + "* " + operands[1]->ref();
            case Opcode::Call: {
                // 区分void和非void函数
                if (type.kind == Kind::Void ) {
                    string result;
                    result = "call " + type.toString() + " " + operands[0]->ref() + "(";
                    for (int i = 1; i < operands.size(); ++i) {
                        result += operands[i]->type.toString() + " " + operands[i]->ref();
                        if (i < operands.size() - 1) result += ", ";
                    }
                    result += ")";
                    return result;
                } 
                else {
                    string result = ref() + " = ";
                    result += "call " + type.toString() + " " + operands[0]->ref() + "(";
                    for (int i = 1; i < operands.size(); ++i) {
                        result += operands[i]->type.toString() + " " + operands[i]->ref();
                        if (i < operands.size() - 1) result += ", ";
                    }
                    result += ")";
                    return result;
                }
            }   
            case Opcode::Gep: {
                // <result> = getelementptr <ty>, <ty>* <ptrval>, {i32 <index>}*
                const auto& base = operands[0];
                string sourceType;
                string baseType;

                if (base->type.kind == Kind::IntPtr || base->type.kind == Kind::CharPtr) {
                    // 数组形参：base 本身已经是 i32* 或 i8*。
                    sourceType = (base->type.kind == Kind::IntPtr) ? "i32" : "i8";
                    baseType = base->type.toString();
                }
                else {
                    // 定长数组：base->type 记录的是整个数组，如 [3 x i32]。
                    sourceType = base->type.toString();
                    baseType = sourceType + "*";
                }

                string result = ref() + " = getelementptr " + sourceType + ", " +
                    baseType + " " + base->ref();
                for (int i = 1; i < operands.size(); ++i) {
                    result += ", " + operands[i]->type.toString() + " " + operands[i]->ref();
                }
                return result;
            }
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
        string result = "define " + returnType.toString() + " " + ref() + "(";
        // 输出形参列表
        for(int i = 0; i < FuncFParams.size(); i++) {
            const auto& arg = FuncFParams[i];
            result += arg.type.toString() + " " + arg.ref();
            if (i < FuncFParams.size() - 1) {
                result += ", ";
            }
        }
        result += ") {\n";
        // 函数体基本块
        for (const auto& block : basicBlocks) {
            result += block->toString();
        }
        result += "}\n";
        return result;
    }
}
