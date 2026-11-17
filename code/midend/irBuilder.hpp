#pragma once

#include <vector>
#include <string>
#include <cstddef>

#include "llvm/module.hpp"
#include "llvm/value.hpp"
#include "llvm/instruction.hpp"
#include "frontend/ast.hpp"
#include "symbolList.hpp"

using namespace std;
using namespace frontend;

namespace midend {

class IRBuilder {
public:
    explicit IRBuilder(const vector<shared_ptr<SymbolList>>& allScopes) 
        : allScope(allScopes) {};           // 构造函数，传入语义分析作用域
    void build(const frontend::Node& root); // 利用ast构建
    const Module& getModule() const;        // 读取module
    
    // 辅助创建llvm类
    shared_ptr<Function> createFunc(const frontend::Node& node);

    // ------------生成LLVM IR的辅助函数------------
    void emitFunc(const frontend::Node& node);
    void emitBlock(const frontend::Node& node);
    void emitDecl(const frontend::Node& node);
    void emitVarDef(const frontend::Node& node);
    void emitStmt(const frontend::Node& node);

    ValuePtr emitExp(const frontend::Node& node);
    ValuePtr emitAddExp(const frontend::Node& node);
    ValuePtr emitMulExp(const frontend::Node& node);

    // scope管理
    void enterScope();
    void exitScope();

    int nextValueId = 0;
    string newValueName();

private:
    // 保存的函数和基本块
    Module module;
    shared_ptr<Function> curFunction;
    shared_ptr<BasicBlock> curBlock;
    
    // scope管理
    const vector<shared_ptr<SymbolList>>& allScope;
    shared_ptr<SymbolList> curScope;
    int cur_scope_num = 1;
};

}