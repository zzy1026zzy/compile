#include "module.hpp"

namespace midend {
    string Module::toString() const {
        string result =
            "declare i32 @get_int()\n"
            "declare i8 @get_char()\n"
            "declare void @get_string(i8*, i32)\n"
            "declare void @put_int(i32)\n"
            "declare void @put_char(i8)\n"
            "declare void @put_string(i8*)\n\n";

        // 输出全局变量
        for (const auto& globalVar : globalVariables) {
            result += globalVar->toString() + "\n";
        }

        // 输出函数
        for (const auto& function : functions) {
            result += function->toString() + "\n";
        }
        return result;
    }
}
