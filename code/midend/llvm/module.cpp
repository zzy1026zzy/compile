#include "module.hpp"

namespace midend {
    string Module::toString() const {
        string result;
        for (const auto& function : functions) {
            result += function->toString();
        }
        return result;
    }
}
