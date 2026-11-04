#pragma once

#include <vector>
#include <string>
#include <cstddef>
#include <memory>
#include "value.hpp"


using namespace std;

namespace midend {

    class Module {
    public:
        vector<shared_ptr<GlobalVariable>> globalVariables;
        vector<shared_ptr<Function>> functions;
    };

}