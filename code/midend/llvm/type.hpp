#pragma once
#include <string>

using namespace std;

namespace midend {
    enum class Kind {
        Void,
        Integer,
        Char,
        Bool,
        
        // 区分数组的int和char类型
        IntArray,
        CharArray,
        IntPtr,
        CharPtr,

        Function,
        Label
    };
    
    class Type {
    public:
        Type(Kind kind = Kind::Void, int arraySize = 0)
            : kind(kind), arraySize(arraySize) {}

        Kind kind = Kind::Void;
        int arraySize = 0;

        string toString() const;
    };
}