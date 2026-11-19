#include "module.hpp"

namespace midend {
    string Module::toString() const {
        string result;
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
