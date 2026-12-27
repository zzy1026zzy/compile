#pragma once

#include <memory>
#include <ostream>
#include <vector>

#include "token.hpp"

using namespace std;

namespace frontend {
    #define NODE_TYPES \
        /* 函数 */ \
        X(COMP_UNIT, CompUnit)                     \
        X(MAIN_FUNC_DEF, MainFuncDef)              \
        X(FUNC_DEF, FuncDef)                       \
        X(FUNC_F_PARAMS, FuncFParams)              \
        X(FUNC_F_PARAM, FuncFParam)                \
        X(FUNC_R_PARAMS, FuncRParams)              \
        \
        /* 声明 */ \
        X(DECL, Decl)                              \
        X(CONST_DECL, ConstDecl)                   \
        X(CONST_DEF, ConstDef)                     \
        X(CONST_INIT_VAL, ConstInitVal)            \
        X(VAR_DECL, VarDecl)                       \
        X(VAR_DEF, VarDef)                         \
        X(INIT_VAL, InitVal)                       \
        \
        /* 语句和类型 */ \
        X(BLOCK, Block)                            \
        X(BLOCK_ITEM, BlockItem)                   \
        X(BTYPE, BType)                            \
        X(FUNC_TYPE, FuncType)                     \
        \
        /* 表达式 */ \
        X(STMT, Stmt)                              \
        X(CASE_STMT, CaseStmt)                     \
        X(EXP, Exp)                                \
        X(COND, Cond)                              \
        X(LVAL, LVal)                              \
        X(PRIMARY_EXP, PrimaryExp)                 \
        X(NUMBER, Number)                          \
        X(UNARY_EXP, UnaryExp)                     \
        X(UNARY_OP, UnaryOp)                       \
        X(MUL_EXP, MulExp)                         \
        X(ADD_EXP, AddExp)                         \
        X(REL_EXP, RelExp)                         \
        X(EQ_EXP, EqExp)                           \
        X(LAND_EXP, LAndExp)                       \
        X(LOR_EXP, LOrExp)                         \
        X(CONST_EXP, ConstExp)                     \
        X(FOR_STMT, ForStmt)                       \
        \
        /* 叶节点保存token信息 */ \
        X(TOKEN_NODE, TokenNode)

    enum class NodeType {
    #define X(type, name) type,
        NODE_TYPES
    #undef X
    };

    class Node;
    using Nodeptr = unique_ptr<Node>;
    ostream& operator<<(ostream& os, NodeType type);

    class Node {
    public:
        Node(NodeType type);
        virtual ~Node() = default;
        NodeType getType() const;
        
        // 子节点相关
        void addChild(Nodeptr child);
        const vector<Nodeptr>& getChildren() const;
        Node& getChild(int index);
        const Node& getChild(int index) const;
        Token node2token() const;

        virtual void output(ostream& os) const;
    
    protected:
        NodeType type;
        vector<Nodeptr> children;

    };

    class TokenNode : public Node {
    public:
        TokenNode(Token token);
        const Token& getToken() const;
        void output(ostream& os) const override;

    private:
        Token token;
    };
}
