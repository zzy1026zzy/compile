#pragma once

#include <vector>
#include <string>
#include <cstddef>
#include <unordered_map>
#include <memory>

#include "symbol.hpp"
#include "error.hpp"

using namespace std;

namespace midend {

    class SymbolList {
    public:
        SymbolList(shared_ptr<SymbolList> par_scope = nullptr, int scope_num = 1);

        // scope管理
        shared_ptr<SymbolList> getParScope() const;           // 获取父作用域
        bool addSymbol(shared_ptr<Symbol> symbol);            // 添加符号
        shared_ptr<Symbol> findCurSymbol(const string& name); // 查找当前作用域符号
        shared_ptr<Symbol> findSymbol(const string& name);    // 查找有效作用域符号
        int getScopeNum() const;                              // 获取作用域序号
        vector<shared_ptr<Symbol>> getSymbolsList();          // 获取当前作用域符号列表

    private:
        shared_ptr<SymbolList> par_scope;                      // 父作用域
        int scope_num = 1;                                     // 作用域计数
        unordered_map<string, shared_ptr<Symbol>> symbolsMap;  // 无序符号表
        vector<shared_ptr<Symbol>> symbolsList;                // 顺序符号表
    };
}
