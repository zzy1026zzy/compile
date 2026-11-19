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
        return ref() + (isConstant ? " = constant " : " = global ") 
            + type.toString() + " " + to_string(initValue);
    }
}