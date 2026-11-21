#include "type.hpp"

namespace midend {
    string Type::toString() const {
        switch (kind) {
            case Kind::Void:     return "void";
            case Kind::Integer:  return "i32";
            case Kind::Char:     return "i8";
            case Kind::Bool:     return "i1";
            
            // 区分数组的int和char类型
            case Kind::IntArray: return "[" + to_string(arraySize) + " x i32]";
            case Kind::CharArray:return "[" + to_string(arraySize) + " x i8]";\
            case Kind::IntPtr:   return "i32*";
            case Kind::CharPtr:  return "i8*";

            case Kind::Function: return "function";
            case Kind::Label:    return "label";
        }
        return "void";
    }
}
