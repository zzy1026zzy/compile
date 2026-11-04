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

    class Value;
    class Symbol {
    public:
        // Symbol构造函数
        Symbol(string name, int declLine, BType bType, 
            bool is_func, bool is_const, bool is_static, bool is_array);
        SymbolType makeSymbolType();

        // LLVM IR, 绑定变量地址
        void setIRValue(shared_ptr<Value> value);
        shared_ptr<Value> getIRValue() const;

        // Symbol类的getter方法
        const string& getName() const;
        int getDeclLine() const;
        BType getBType() const;
        
        bool isFunc() const;
        bool isConst() const;
        bool isStatic() const;
        bool isArray() const;

    private:
        string name; 
        int declLine;

        BType bType;
        bool is_func;
        bool is_const;
        bool is_static;
        bool is_array;
        SymbolType symbolType;

        //LLVM IR 绑定变量
        shared_ptr<Value> irValue;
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
