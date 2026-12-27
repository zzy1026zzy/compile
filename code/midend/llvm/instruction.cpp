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

    string Instruction::toString() const {
        switch (opcode) {
            case Opcode::Add:
            case Opcode::Sub:
            case Opcode::Mul:
            case Opcode::Sdiv:
            case Opcode::Srem:
            case Opcode::Udiv:
            case Opcode::Urem:
            case Opcode::Or:
            case Opcode::And: 
            {
                const char* operation = opcode == Opcode::Add ? "add" :
                                        opcode == Opcode::Sub ? "sub" :
                                        opcode == Opcode::Mul ? "mul" : 
                                        opcode == Opcode::Sdiv ? "sdiv" :
                                        opcode == Opcode::Srem ? "srem" :
                                        opcode == Opcode::Udiv ? "udiv" :
                                        opcode == Opcode::Urem ? "urem" :
                                        opcode == Opcode::And ? "and" : "or";
                return ref() + " = " + operation + " " + type.toString() + " " +
                    operands[0]->ref() + ", " + operands[1]->ref();
            }
            
            case Opcode::Icmp:
                return ref() + " = icmp " + cond + " " + operands[0]->type.toString() + " " +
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
            case Opcode::Br: {
                if (operands.size() == 1) {
                    return "br label " + operands[0]->ref();
                } 
                else if (operands.size() == 3) {
                    return "br i1 " + operands[0]->ref() + 
                    ", label " + operands[1]->ref() + 
                    ", label " + operands[2]->ref();
                }
                break;
            }
            case Opcode::Switch: {
                // swtich语句
                string result = "switch " + operands[0]->type.toString() + " " + operands[0]->ref() +
                    ", label " + operands[1]->ref() + " [";

                // case语句
                for (int i = 2; i < operands.size(); i += 2) {
                    result += "\n  " + operands[i]->type.toString() + " " + operands[i]->ref() +
                        ", label " + operands[i + 1]->ref();
                }
                result += "\n]";
                return result;
            }
            case Opcode::Phi: {
                string result = ref() + " = phi " + type.toString() + " ";
                for (size_t i = 0; i < operands.size(); i += 2) {
                    if (i != 0) {
                        result += ", ";
                    }
                    result += "[ " + operands[i]->ref() + ", " + operands[i + 1]->ref() + " ]";
                }
                return result;
            }
        }
        throw std::runtime_error("Unsupported IR opcode");
    }

    string BasicBlock::ref() const {
        return "%" + name;
    }

    string BasicBlock::toString() const {
        string result = name + ":\n";
        for (const auto& instruction : instructions) {
            result += "  " + instruction->toString() + "\n";
        }
        return result;
    }

    string Function::ref() const {
        return "@" + name;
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

    // ------------- 构造指令工厂 ------------- 

    // %result = alloca <T>
    shared_ptr<Instruction> makeAlloca(string result, Type storageType) {
        auto inst = make_shared<Instruction>();
        inst->opcode = Opcode::Alloca;
        inst->name = result;
        inst->type = storageType;
        return inst;
    }

    // %result = load <T>, <T>* <address>
    shared_ptr<Instruction> makeLoad(string result, ValuePtr address) {
        auto inst = make_shared<Instruction>();
        inst->opcode = Opcode::Load;
        inst->name = result;
        inst->type = address->type;
        if (address->type.kind == Kind::IntPtr) {
            inst->type.kind = Kind::Integer;
        } else if (address->type.kind == Kind::CharPtr) {
            inst->type.kind = Kind::Char;
        }
        inst->operands.push_back(address);
        return inst;
    }

    // store <T> <value>, <T>* <address>
    shared_ptr<Instruction> makeStore(ValuePtr value, ValuePtr address) {
        auto inst = make_shared<Instruction>();
        inst->opcode = Opcode::Store;
        inst->type = value->type; // Store指令的类型与值类型相同
        inst->operands.push_back(value);
        inst->operands.push_back(address);
        return inst;
    }

    // ret void
    // ret <T>
    shared_ptr<Instruction> makeRet(ValuePtr value) {
        auto inst = make_shared<Instruction>();
        inst->opcode = Opcode::Ret;

        if (value) {
            inst->type = value->type;
            inst->operands = {value};
        } 
        else {
            inst->type.kind = Kind::Void;
        }

        return inst;
    }

    // %result = getelementptr [N x T], [N x T]* <base>, i32 0, i32 <index>
    // %result = getelementptr T, T* <base>, i32 <index>
    shared_ptr<Instruction> makeGep(
        string result, ValuePtr base, ValuePtr index) {
        auto inst = make_shared<Instruction>();
        inst->opcode = Opcode::Gep;
        inst->name = result;
        inst->operands.push_back(base);

        // 对于数组类型，添加一个0索引
        if (base->type.kind == Kind::IntArray || base->type.kind == Kind::CharArray) {
            inst->operands.push_back(makeIntConstant(Type{Kind::Integer}, 0));
        }
        inst->operands.push_back(index);

        if (base->type.kind == Kind::IntArray || base->type.kind == Kind::IntPtr) {
            inst->type.kind = Kind::IntPtr;
        } 
        else if (base->type.kind == Kind::CharArray || base->type.kind == Kind::CharPtr) {
            inst->type.kind = Kind::CharPtr;
        } 
        return inst;
    }

    // %result = <opcode> <ty> <op1>, <op2>
    shared_ptr<Instruction> makeBinary(string result, Opcode opcode, ValuePtr op1, ValuePtr op2) {
        auto inst = make_shared<Instruction>();
        inst->name = result;
        inst->opcode = opcode;
        inst->type = op1->type;
        inst->operands = {op1, op2};
        return inst;
    }

    // %result = or i1 <op1>, <op2>
    shared_ptr<Instruction> makeOr(string result, ValuePtr op1, ValuePtr op2) {
        auto inst = make_shared<Instruction>();
        inst->name = result;
        inst->opcode = Opcode::Or;
        inst->type.kind = Kind::Bool;
        inst->operands = {op1, op2};
        return inst;
    }

    // %result = and i1 <op1>, <op2>
    shared_ptr<Instruction> makeAnd(string result, ValuePtr op1, ValuePtr op2) {
        auto inst = make_shared<Instruction>();
        inst->name = result;
        inst->opcode = Opcode::And;
        inst->type.kind = Kind::Bool;
        inst->operands = {op1, op2};
        return inst;
    }

    // %result = icmp <cond> <ty> <op1>, <op2>
    shared_ptr<Instruction> makeIcmp(string result, string cond, ValuePtr op1, ValuePtr op2) {
        auto inst = make_shared<Instruction>();
        inst->name = result;
        inst->opcode = Opcode::Icmp;
        inst->type.kind = Kind::Bool;
        inst->operands = {op1, op2};
        inst->cond = cond; // 设置条件
        return inst;
    }

    // br label <target>
    shared_ptr<Instruction> makeBr(BlockPtr target) {
        auto inst = make_shared<Instruction>();
        inst->opcode = Opcode::Br;
        inst->operands.push_back(target);
        return inst;
    }

    // br i1 <cond>, label <T>, label <F>
    shared_ptr<Instruction> makeCondBr
        (ValuePtr condition, BlockPtr onTrue, BlockPtr onFalse) {
        auto inst = make_shared<Instruction>();
        inst->opcode = Opcode::Br;
        inst->operands.push_back(condition);
        inst->operands.push_back(onTrue);
        inst->operands.push_back(onFalse);
        return inst;
    }

    // switch <ty> <value>, label <default_dest> [ <ty> <case_val>, label <case_dest>...]
    shared_ptr<Instruction> makeSwitch(
        ValuePtr value,
        BlockPtr defaultBlock,
        const vector<pair<ValuePtr, BlockPtr>>& cases) {
        auto inst = make_shared<Instruction>();
        inst->opcode = Opcode::Switch;
        inst->operands.push_back(value);
        inst->operands.push_back(defaultBlock);
        for (const auto& casePair : cases) {
            inst->operands.push_back(casePair.first);  // case value
            inst->operands.push_back(casePair.second); // case destination block
        }
        return inst;
    }

    // %result = phi <ty> [ <value>, <predecessor> ], ...
    shared_ptr<Instruction> makePhi(string result, Type type) {
        auto inst = make_shared<Instruction>();
        inst->opcode = Opcode::Phi;
        inst->name = result;
        inst->type = type;
        return inst;
    }
}
