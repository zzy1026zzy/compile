#pragma once

#include <vector>
#include <string>
#include <memory>
#include "value.hpp"
#include "instruction.hpp"


using namespace std;

namespace midend {

    class Module {
    public:
        vector<shared_ptr<GlobalVariable>> globalVariables;
        vector<shared_ptr<Function>> functions;

        string toString() const;
    };

}