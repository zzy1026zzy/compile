#pragma once
#include <string>

using namespace std;

namespace midend {
    enum class Kind {
        Void,
        Integer,
        Char,
        Bool,
        Pointer,
        Array,
        Function,
        Label
    };
    
    class Type {
    public:
        Kind kind = Kind::Void;
        int arrSize = 0;

        string toString() const;
    };
}