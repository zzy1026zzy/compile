
#include <vector>
#include <string>
#include <cstddef>
#include <unordered_map>

#include "frontend/ast.hpp"
#include "symbol.hpp"

using namespace std;

namespace midend {

    bool isSameType(Symbol& sym1, Symbol& sym2) {
        return sym1.getBType() == sym2.getBType() && sym1.isArray() == sym2.isArray();
    }

    Symbol::Symbol(string name, int declLine, BType btype,
                bool is_func, bool is_const, bool is_static, bool is_array)
        : name(move(name)), declLine(declLine), bType(btype),
        is_func(is_func), is_const(is_const), is_static(is_static), is_array(is_array) {
    }

    SymbolType Symbol::makeSymbolType() {
        if (is_func) {
            symbolType = bType == BType::INT ? SymbolType::IntFunc
                        : bType == BType::CHAR ? SymbolType::CharFunc
                                               : SymbolType::VoidFunc;
            return symbolType;
        }

        if (bType == BType::INT) {
            symbolType = is_array
                ? (is_const ? SymbolType::ConstIntArray
                            : is_static ? SymbolType::StaticIntArray
                                        : SymbolType::IntArray)
                : (is_const ? SymbolType::ConstInt
                            : is_static ? SymbolType::StaticInt
                                        : SymbolType::Int);
        } 
        else {
            symbolType = is_array
                ? (is_const ? SymbolType::ConstCharArray
                            : is_static ? SymbolType::StaticCharArray
                                        : SymbolType::CharArray)
                : (is_const ? SymbolType::ConstChar
                            : is_static ? SymbolType::StaticChar
                                        : SymbolType::Char);
        }
        return symbolType;
    }

    // LLVM IR, 绑定变量地址
    void Symbol::setIRValue(shared_ptr<Value> value) {
        irValue = move(value);
    }

    shared_ptr<Value> Symbol::getIRValue() const {
        return irValue;
    }

    // Symbol类的getter方法
    const string& Symbol::getName() const {
        return name;
    }

    int Symbol::getDeclLine() const {
        return declLine;
    }

    BType Symbol::getBType() const {
        return bType;
    }

    bool Symbol::isFunc() const {
        return is_func;
    }

    bool Symbol::isConst() const {
        return is_const;
    }

    bool Symbol::isStatic() const {
        return is_static;
    }

    bool Symbol::isArray() const {
        return is_array;
    }

    // FuncSymbol类的实现
    FuncSymbol::FuncSymbol(string name, int declLine, BType bType, 
                bool is_func, bool is_const, bool is_static, bool is_array)
        : Symbol(name, declLine, bType, is_func, is_const, is_static, is_array) {
    }

    void FuncSymbol::addParamSymbol(shared_ptr<Symbol> symbol) {
        paramSymbols.push_back(symbol);
    }

    int FuncSymbol::getParamCount() {
        return paramSymbols.size();
    }
    vector<shared_ptr<Symbol>>& FuncSymbol::getParamSymbols() {
        return paramSymbols;
    }
}
