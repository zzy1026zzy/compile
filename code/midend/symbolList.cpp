
#include <vector>
#include <string>
#include <cstddef>
#include <unordered_map>

#include "frontend/ast.hpp"
#include "error.hpp"
#include "symbolList.hpp"

using namespace std;
using namespace frontend;

namespace midend {
    SymbolList::SymbolList(shared_ptr<SymbolList> par_scope, int scope_num)
        : par_scope(par_scope), scope_num(scope_num) {
    }

    shared_ptr<SymbolList> SymbolList::getParScope() const {
        return par_scope;
    }

    bool SymbolList::addSymbol(shared_ptr<Symbol> symbol) {
        const string& name = symbol->getName();

        // b类错误：重复定义符号
        if(findCurSymbol(name) != nullptr) {
            Errors.addError(symbol->getDeclLine(), 'b');
            return false;
        }

        // 添加到无序和有序符号表
        symbolsMap[name] = symbol;
        symbolsList.push_back(symbol);
        return true; 
    }

    shared_ptr<Symbol> SymbolList::findCurSymbol(const string& name) {
        auto it = symbolsMap.find(name);
        if (it != symbolsMap.end()) {
            return it->second;
        }
        return nullptr;
    }

    shared_ptr<Symbol> SymbolList::findSymbol(const string& name) {
        SymbolList *cur_scope = this;
        while(cur_scope != nullptr) {
            auto symbol = cur_scope->findCurSymbol(name);
            if (symbol != nullptr) {
                return symbol;
            }
            cur_scope = cur_scope->getParScope().get();
        }
        return nullptr;
    }

    int SymbolList::getScopeNum() const {
        return scope_num;
    }

    vector<shared_ptr<Symbol>> SymbolList::getSymbolsList() {
        return symbolsList;
    }
}
