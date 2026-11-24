#include "value.hpp"

using namespace std;

namespace midend {
    // ConstInt::ref()：返回整数常量的字符串表示。
    string ConstantInt::ref() const {
        return to_string(value);
    }

    // ConstChar::ref()：返回字符常量的字符串表示。
    string ConstantChar::ref() const {
        return to_string(static_cast<int>(value));
    }

    // Argument::ref()：返回参数的字符串表示。
    string Argument::ref() const {
        return "%" + to_string(index);
    }

    // GlobalVariable::ref()：返回全局变量的字符串表示。
    string GlobalVariable::ref() const {
        return "@" + name;
    }

    string GlobalVariable::toString() const {
        string result = ref() +  " = " 
            + (isInternal ? "internal " : "")
            + (isConstant ? "constant " : "global ") 
            + type.toString() + " ";

        if(type.kind != Kind::IntArray && type.kind != Kind::CharArray) {
            return result + to_string(initValue);
        } 
        
        // 数组类型的初始化值
        result += "[";
        for (int i = 0; i < initValues.size(); ++i) {
            if (i > 0) {
                result += ", ";
            }
            result += initValues[i]->type.toString() + " " + initValues[i]->ref();
        }
        result += "]";
        return result;
    }

    //------------- 构造指令工厂 -------------
    ValuePtr makeIntConstant(Type type, int value) {
        auto constant = make_shared<ConstantInt>();
        constant->type = type;
        constant->value = value;
        return constant;
    }

    // @<name> = [internal] global <type> <init>
    shared_ptr<GlobalVariable> makeGlobal(string name, Type type, int init, 
            bool isInternal, bool isConstant) {
        auto global = make_shared<GlobalVariable>();
        global->name = name; 
        global->type = type;
        global->initValue = init;
        global->isInternal = isInternal;
        global->isConstant = isConstant;
        return global;
    }

    // @<name> = [internal] global <type> [<initValues>]
    shared_ptr<GlobalVariable> makeGlobal(string name, Type type, const vector<ValuePtr>& initValues, 
            bool isInternal, bool isConstant) {
        auto global = make_shared<GlobalVariable>();
        global->name = name; 
        global->type = type;
        global->initValues = initValues;
        global->isInternal = isInternal;
        global->isConstant = isConstant;
        return global;
    }
}