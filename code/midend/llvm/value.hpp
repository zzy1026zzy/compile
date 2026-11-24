#pragma once

#include <vector>
#include <string>
#include <cstddef>
#include <memory>
#include "type.hpp"

using namespace std;

namespace midend {
    class Value;
    class Instruction;
    using ValuePtr = shared_ptr<Value>;

    // Value类：LLVM IR中的可引用的值，包括常量、变量、函数等
    class Value {
    public:
        Type type;
        string name;
        bool isInternal = false; // 用于全局变量，表示是否为静态变量

        virtual string ref() const = 0; 
        virtual string toString() const { return ref(); }
        virtual ~Value() = default;
    };

    // ConstantInt类：表示整数常量
    class ConstantInt : public Value {
    public:
        int value;
        string ref() const;
    };

    // ConstantChar类：表示字符常量
    class ConstantChar : public Value {
    public:
        char value;
        string ref() const;
    };
    
    // Argument类：表示函数参数
    class Argument : public Value {
    public:
        int index;
        string ref() const;
    };

    // GlobalVariable类：表示全局变量
    class GlobalVariable : public Value {
    public:
        bool isConstant = false;
        int initValue = 0; // 初始化值
        vector<ValuePtr> initValues; // 初始化值列表
        string ref() const;
        string toString() const;
    };

    // ------------- 构造指令工厂 ------------- 
    ValuePtr makeIntConstant(Type type, int value);

    shared_ptr<GlobalVariable> makeGlobal(
        string name, Type type, int init, bool isInternal, bool isConstant);
    
    shared_ptr<GlobalVariable> makeGlobal(
        string name, Type type, const vector<ValuePtr>& initValues, bool isInternal, bool isConstant);
}