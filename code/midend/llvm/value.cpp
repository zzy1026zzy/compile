#pragma once

#include "value.hpp"

using namespace std;

namespace midend {
    // ConstantInt::ref()：输出 2，不加 %。
    // Instruction::ref()：输出 % 加编号，例如 %0。
    // Argument::ref()：输出参数的 % 引用。
    // GlobalVariable::ref() 和 Function::ref()：输出 @ 加名字。
    // Instruction::toString()：根据 opcode 输出完整指令。
    // BasicBlock::toString()：输出标签，再逐条调用 Instruction::toString()。
    // Function::toString()：输出函数头和基本块。
    // Module::toString()：先输出全局变量，再输出函数。
    // Type::toString()：输出 i32、`i8`、`void` 等类型文本。

    string ConstantInt::ref() const {
        return to_string(value);
    }
    string ConstantChar::ref() const {
        return to_string(static_cast<int>(value));
    }
    string Argument::ref() const {
        return "%" + to_string(index);
    }
    string GlobalVariable::ref() const {
        return "@" + name;
    }
}