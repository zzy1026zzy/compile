#pragma once

#include <vector>
#include <string>
#include <utility>
#include <memory>
#include "value.hpp"

using namespace std;

namespace midend {
    enum class Opcode {
        // 算术运算
        Add,
        Sub,
        Mul,
        Sdiv,
        Srem,
        Udiv,
        Urem,

        // 逻辑运算
        Or,
        And,
        Icmp,
        Zext,

        // llvm IR指令
        Alloca,
        Load,
        Store,
        Ret,
        Br,
        Call,
        Trunc,
        Gep,     //计算地址
        Switch,  // switch指令
        Phi,
    };

    class BasicBlock;
    using BlockPtr = shared_ptr<midend::BasicBlock>;
    class Function;
    using FunctionPtr = shared_ptr<Function>;

    // Instruction类：表示LLVM IR中的指令
    class Instruction : public Value {
    public:
        Opcode opcode;
        vector<ValuePtr> operands;
        string cond;                       // 用于icmp指令，表示条件（如 "eq", "ne", "slt" 等）
        string ref() const override;       // 例如 "%0"
        string toString() const override;  // 例如 "%0 = add i32 %1, %2"
    };

    // BasicBlock类：表示基本块
    class BasicBlock : public Value {
    public:
        vector<shared_ptr<Instruction>> instructions;
        string ref() const override;
        string toString() const override;
    };

    // Function类：表示函数
    class Function : public Value {
    public:
        vector<Argument> FuncFParams;
        vector<shared_ptr<BasicBlock>> basicBlocks;
        Type returnType;
        string ref() const override;
        string toString() const override;
    };


    // ------------- 构造指令工厂 ------------- 

    // %result = alloca <T>
    shared_ptr<Instruction> makeAlloca(string result, Type storageType);

    // %result = load <T>, <T>* <address>
    shared_ptr<Instruction> makeLoad(string result, ValuePtr address);

    // store <T> <value>, <T>* <address>
    shared_ptr<Instruction> makeStore(ValuePtr value, ValuePtr address);

    // ret void
    // ret <T>
    shared_ptr<Instruction> makeRet(ValuePtr value);

    // %result = getelementptr [N x T], [N x T]* <base>, i32 0, i32 <index>
    // %result = getelementptr T, T* <base>, i32 <index>
    shared_ptr<Instruction> makeGep(
        string result, ValuePtr base, ValuePtr index);

    // %result = <opcode> <ty> <op1>, <op2>
    // 同型二元算术指令：add、sub、mul、sdiv、udiv、srem、urem
    shared_ptr<Instruction> makeBinary(string result, Opcode opcode, ValuePtr op1, ValuePtr op2);

    // <res> = or <ty> <op1>, <op2>
    shared_ptr<Instruction> makeOr(string result, ValuePtr op1, ValuePtr op2);

    // <res> = and <ty> <op1>, <op2>
    shared_ptr<Instruction> makeAnd(string result, ValuePtr op1, ValuePtr op2);

    // <res> = icmp <cond> <ty> <op1>, <op2>
    // 整数比较（返回 i1）。有符号：slt/sle/sgt/sge；无符号：ult/ule/ugt/uge；通用：eq/ne
    shared_ptr<Instruction> makeIcmp(string result, string cond, ValuePtr op1, ValuePtr op2);

    // br label <target>
    shared_ptr<Instruction> makeBr(BlockPtr target);

    // br i1 <condition>, label <onTrue>, label <onFalse>
    shared_ptr<Instruction> makeCondBr(
        ValuePtr condition,
        BlockPtr onTrue,
        BlockPtr onFalse);

    // switch <ty> <value>, label <default_dest> [ <ty> <case_val>, label <case_dest>...]
    shared_ptr<Instruction> makeSwitch(
        ValuePtr value,
        BlockPtr defaultBlock,
        const vector<pair<ValuePtr, BlockPtr>>& cases);

    // %result = phi <ty> [ <value>, <predecessor> ], ...
    // operands 按 [value, predecessor] 两项一组保存。
    shared_ptr<Instruction> makePhi(string result, Type type);
}
