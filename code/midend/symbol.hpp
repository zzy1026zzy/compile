#pragma once

#include <vector>
#include <string>
#include <cstddef>
#include <memory>
#include <ostream>

using namespace std;

#define SYMBOL_TYPE_LIST \
    X(Int) \
    X(ConstInt) \
    X(StaticInt) \
    X(IntArray) \
    X(ConstIntArray) \
    X(StaticIntArray) \
    X(Char) \
    X(ConstChar) \
    X(StaticChar) \
    X(CharArray) \
    X(ConstCharArray) \
    X(StaticCharArray) \
    X(IntFunc) \
    X(CharFunc) \
    X(VoidFunc)

namespace midend {
    enum class SymbolType {
    #define X(type) type,
        SYMBOL_TYPE_LIST
    #undef X
    };

    ostream& operator<<(ostream& os, SymbolType symbolType);

    enum class BType {
        INT,
        CHAR,
        VOID
    };

    class Symbol;
    bool isSameType(Symbol& sym1, Symbol& sym2);

    class Symbol {
    public:
        // Symbol构造函数
        Symbol(string name, int declLine, BType bType, 
            bool is_func, bool is_const, bool is_static, bool is_array);
        SymbolType makeSymbolType();

        const string& getName() const;
        int getDeclLine() const;
        BType getBType() const;
        
        bool isFunc() const;
        bool isConst() const;
        bool isStatic() const;
        bool isArray() const;

    private:
        // 基本属性
        string name; 
        int declLine;

        // 特殊属性
        BType bType;
        bool is_func;
        bool is_const;
        bool is_static;
        bool is_array;
        SymbolType symbolType;
    };

    class FuncSymbol : public Symbol {
        public:
            FuncSymbol(string name, int declLine, BType bType, 
                bool is_func, bool is_const, bool is_static, bool is_array);
            void addParamSymbol(shared_ptr<Symbol> symbol);
            int getParamCount();
            vector<shared_ptr<Symbol>>& getParamSymbols();
        private:
            vector<shared_ptr<Symbol>> paramSymbols; // 参数符号表
    };
}
