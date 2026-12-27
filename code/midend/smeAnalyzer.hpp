#pragma once

#include <vector>
#include <string>
#include <cstddef>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "symbol.hpp"
#include "symbolList.hpp"
#include "frontend/ast.hpp"

using namespace std;
using namespace frontend;

namespace midend {
    struct ExprInfo {
        BType type;
        bool is_array;
        bool is_valid;
    };

    class SemAnalyser {
    public:
        // 遍历分派
        explicit SemAnalyser(shared_ptr<SymbolList> symbolList);
        void analyze(Node& node);
        void analyzeChildren(Node& node);
        // llvm:添加读取接口
        const vector<shared_ptr<SymbolList>>& getAllScopes() const;

    private:
        // scope管理
        void push_scope(); 
        void pop_scope(); 

        // 解析核心语法成分
        void visitConstDecl(Node& node);
        void visitVarDecl(Node& node);
        void visitInitializer(Node& node);
        void visitFuncDef(Node& node);
        void visitMainFuncDef(Node& node);
        void visitFuncFParam(Node& node, FuncSymbol& funcSymbol);

        // Stmt 系列
        void visitStmt(Node& node);
        void visitAssignStmt(Node& node);
        void visitIfStmt(Node& node);
        void visitWhileStmt(Node& node);
        void visitSwitchStmt(Node& node);
        void visitReturnStmt(Node& node);
        void visitPrintfStmt(Node& node);
        void visitCinStmt(Node& node);

        // 分派表达式解析
        ExprInfo visitExp(Node& node);
        ExprInfo visitLVal(Node& node);
        ExprInfo checkWritableLVal(Node& node);
        ExprInfo visitUnaryExp(Node& node);
        ExprInfo visitFuncCall(Node& node);
        ExprInfo visitBinaryExp(Node& node);

        bool isSameExpType(const ExprInfo& exp1, const ExprInfo& exp2);
        bool isFuncCall(Node& node);
        bool hasReturn(Node& node);
        int getNodeLine(Node& node);

    public:
        // 输出符号表
        void output(ostream& os) const;

    private:
        int cur_scope_num = 1;                    // 当前作用域编号 
        shared_ptr<SymbolList> cur_scope;         // 当前符号表
        vector<shared_ptr<SymbolList>> allScopes; // 所有作用域

        BType returnType; // 函数返回类型
        int loopDepth = 0;    // 循环嵌套深度
        int switchDepth = 0;  // switch嵌套深度
    };
}
