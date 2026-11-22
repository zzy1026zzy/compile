#pragma once

#include <vector>
#include <string>
#include <cstddef>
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

        // llvm IR指令
        Alloca,
        Load,
        Store,
        Ret,
        Br,
        Call,
        IcmpEq,
        Zext,
        Trunc,
        Gep     //计算地址
    };

    // Instruction类：表示LLVM IR中的指令
    class Instruction : public Value {
    public:
        Opcode opcode;
        vector<ValuePtr> operands;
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
}