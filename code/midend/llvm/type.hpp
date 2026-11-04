#pragma once

#include <vector>
#include <string>
#include <cstddef>
#include <memory>

using namespace std;

namespace midend {
    enum class Kind {
        Void,
        Integer,
        Char,
        Pointer,
        Array,
        Function,
        Label
    };
    
    class Type {
    public:
        Kind kind;
        int arraySize;
    };
}