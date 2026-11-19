#include "type.hpp"

namespace midend {
    string Type::toString() const {
        switch (kind) {
            case Kind::Void:     return "void";
            case Kind::Integer:  return "i32";
            case Kind::Char:     return "i8";
            case Kind::Bool:     return "i1";
            case Kind::Pointer:  return "ptr";
            case Kind::Array:    return "[" + to_string(arrSize) + " x i32]";
            case Kind::Function: return "function";
            case Kind::Label:    return "label";
        }
        return "void";
    }
}
