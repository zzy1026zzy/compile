#pragma once

#include <vector>
#include <string>
#include <unordered_set>

#include "llvm/module.hpp"
#include "llvm/value.hpp"
#include "llvm/instruction.hpp"
#include "llvm/type.hpp"
#include "frontend/ast.hpp"
#include "symbolList.hpp"

using namespace std;
using namespace frontend;
using BlockPtr = shared_ptr<midend::BasicBlock>;

namespace midend {
struct ConstExpResult {
    int value;
    Kind kind;
};

class IRBuilder {
public:
    explicit IRBuilder(const vector<shared_ptr<SymbolList>>& allScopes) 
        : allScope(allScopes) {};           // 构造函数，传入语义分析作用域
    void build(const frontend::Node& root); // 利用ast构建
    const Module& getModule() const;        // 读取module
    
    // ------------生成LLVM IR的工具函数------------
    shared_ptr<Function> createFunc(const frontend::Node& node);
    ConstExpResult evalConstExp(const frontend::Node& node);
    shared_ptr<Function> makeExternalFunc(const string& name);

    shared_ptr<BasicBlock> createBlock(const string& name);
    void startBlock(const shared_ptr<BasicBlock>& block);
    bool isTerminated(const shared_ptr<BasicBlock>& block) const;
    ValuePtr BooltoInt(ValuePtr value);

    // ------------生成LLVM IR的核心函数------------
    void emitFunc(const frontend::Node& node);
    void emitBlock(const frontend::Node& node);
    void emitDecl(const frontend::Node& node);
    void emitDef(const frontend::Node& node); // 包含了VarDef和ConstDef
    void emitScalarDef(const frontend::Node& node);
    void emitArrayDef(const frontend::Node& node);

    void emitStmt(const frontend::Node& node);
    void emitPrintf(const frontend::Node& node);
    void emitIf(const frontend::Node& node);
    void emitWhile(const frontend::Node& node);

    void emitCond(const Node& node, const BlockPtr& onTrue, const BlockPtr& onFalse);
    void emitLOrExp(const Node& node, const BlockPtr& onTrue, const BlockPtr& onFalse);
    void emitLAndExp(const Node& node, const BlockPtr& onTrue, const BlockPtr& onFalse);
    ValuePtr emitEqExp(const Node& node);
    ValuePtr emitRelExp(const Node& node);

    ValuePtr emitExp(const frontend::Node& node);
    ValuePtr emitUnaryExp(const frontend::Node& node);
    ValuePtr emitCall(const shared_ptr<Function>& function,
                            const vector<ValuePtr>& args);
    ValuePtr emitAddExp(const frontend::Node& node);
    ValuePtr emitMulExp(const frontend::Node& node);
    ValuePtr emitLValAddress(const frontend::Node& node);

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
    int nextBlockId = 0;
    
    // 记录当前可见的符号
    unordered_set<const Symbol*> visibleSymbols;
    shared_ptr<Symbol> findVisibleSymbol(const string& name);

    // 栈记录当前语句里的 break / continue 应该跳到哪里。
    vector<BlockPtr> breakTargets;
    vector<BlockPtr> continueTargets;
};

}