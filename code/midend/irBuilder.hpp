#pragma once

#include <vector>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "llvm/module.hpp"
#include "llvm/value.hpp"
#include "llvm/instruction.hpp"
#include "llvm/type.hpp"
#include "frontend/ast.hpp"
#include "symbolList.hpp"

using namespace std;
using namespace frontend;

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
    Module& getModule();                    // 中端优化直接修改module
    
    // ------------生成LLVM IR的工具函数------------
    // 函数创建
    FunctionPtr createFunc(const Node& node);
    FunctionPtr createExternalFunc(const string& name);

    // 基本块管理
    BlockPtr createBlock(const string& name);
    void startBlock(const BlockPtr& block);
    bool isBlockTerminated(const BlockPtr& block) const;

    // 表达式辅助函数
    // 注意！如果计算有新增指令，也需要在 evalConstExp 同样加入修改
    ConstExpResult evalConstExp(const Node& node);
    ValuePtr emitBoolToInt(ValuePtr value);

    // 命名管理
    string newValueName();

    // ------------生成LLVM IR的核心函数------------
    void emitFunc(const Node& node);
    void emitBlock(const Node& node);
    void emitDecl(const Node& node);
    void emitDef(const Node& node); // 包含了VarDef和ConstDef
    void emitScalarDef(const Node& node);
    void emitArrayDef(const Node& node);
    shared_ptr<Instruction> emitLocalAlloca(const string& name, Type storageType);

    // Stmt 部分
    void emitStmt(const Node& node);
    void emitPrintf(const Node& node);
    void emitIf(const Node& node);
    void emitWhile(const Node& node);
    void emitSwitch(const Node& node);
    void emitCaseStmt(const Node& node);
    void emitFor(const Node& node);
    void emitForStmt(const Node& node);

    // Exp 部分
    void emitCond(const Node& node, const BlockPtr& onTrue, const BlockPtr& onFalse);
    void emitLOrExp(const Node& node, const BlockPtr& onTrue, const BlockPtr& onFalse);
    void emitLAndExp(const Node& node, const BlockPtr& onTrue, const BlockPtr& onFalse);
    ValuePtr emitEqExp(const Node& node);
    ValuePtr emitRelExp(const Node& node);

    ValuePtr emitExp(const Node& node);
    ValuePtr emitUnaryExp(const Node& node);
    ValuePtr emitCall(const FunctionPtr& function,
                            const vector<ValuePtr>& args);
    ValuePtr emitBinary(Opcode opcode, ValuePtr lhs, ValuePtr rhs);
    ValuePtr emitAddExp(const Node& node);
    ValuePtr emitMulExp(const Node& node);
    ValuePtr emitLValAddress(const Node& node);

    // scope管理
    void enterScope();
    void exitScope();

    int nextValueId = 0;

private:
    // irBuilder遍历中，当前所在函数和基本块
    Module module;
    FunctionPtr curFunction;
    BlockPtr curBlock;
    
    // scope管理
    const vector<shared_ptr<SymbolList>>& allScope;
    shared_ptr<SymbolList> curScope;
    int cur_scope_num = 1;
    int nextBlockId = 0;
    
    // 记录当前可见的符号
    unordered_set<const Symbol*> visibleSymbols;
    // fix: 按符号保存标量常量的初值，同名常量在不同作用域互不影响。
    unordered_map<const Symbol*, ConstExpResult> scalarConstValues;
    shared_ptr<Symbol> findVisibleSymbol(const string& name);

    // 栈记录当前语句里的 break / continue 应该跳到哪里。
    vector<BlockPtr> breakTargets;
    vector<BlockPtr> continueTargets;
};

}
