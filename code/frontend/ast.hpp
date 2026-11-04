#pragma once

#include <cstddef>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "token.hpp"

using namespace std;

namespace frontend {
    enum class NodeType {
        // 函数
        COMP_UNIT,
        MAIN_FUNC_DEF,
        FUNC_DEF,
        FUNC_F_PARAMS,
        FUNC_F_PARAM,
        FUNC_R_PARAMS,

        // 声明
        DECL,
        CONST_DECL,
        CONST_DEF,
        CONST_INIT_VAL,
        VAR_DECL,
        VAR_DEF,
        INIT_VAL,

        // 语句和类型
        BLOCK,
        BLOCK_ITEM,
        BTYPE,
        FUNC_TYPE,

        // 表达式
        STMT,
        CASE_STMT,
        EXP,
        COND,
        LVAL,
        PRIMARY_EXP,
        NUMBER,
        UNARY_EXP,
        UNARY_OP,
        MUL_EXP,
        ADD_EXP,
        REL_EXP,
        EQ_EXP,
        LAND_EXP,
        LOR_EXP,
        CONST_EXP,

        // 叶节点保存token信息
        TOKEN_NODE
    };

    class Node;
    using Nodeptr = unique_ptr<Node>;
    ostream& operator<<(ostream& os, NodeType type);

    class Node {
    public:
        Node(NodeType type);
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

    class CompUnit : public Node {
    public:
        CompUnit();
    };

    class MainFuncDef : public Node {
    public:
        MainFuncDef();
    };

    class FuncDef : public Node {
    public:
        FuncDef();
    };

    class FuncFParams : public Node {
    public:
        FuncFParams();
    };

    class FuncFParam : public Node {
    public:
        FuncFParam();
    };

    class FuncRParams : public Node {
    public:
        FuncRParams();
    };

    class Decl : public Node {
    public:
        Decl();
    };

    class ConstDecl : public Node {
    public:
        ConstDecl();
    };

    class ConstDef : public Node {
    public:
        ConstDef();
    };

    class ConstInitVal : public Node {
    public:
        ConstInitVal();
    };

    class VarDecl : public Node {
    public:
        VarDecl();
    };

    class VarDef : public Node {
    public:
        VarDef();
    };

    class InitVal : public Node {
    public:
        InitVal();
    };

    class Block : public Node {
    public:
        Block();
    };

    class BlockItem : public Node {
    public:
        BlockItem();
    };

    class BType : public Node {
    public:
        BType();
    };

    class FuncType : public Node {
    public:
        FuncType();
    };

    class Stmt : public Node {
    public:
        Stmt();
    };

    class CaseStmt : public Node {
    public:
        CaseStmt();
    };

    class Exp : public Node {
    public:
        Exp();
    };

    class Cond : public Node {
    public:
        Cond();
    };

    class LVal : public Node {
    public:
        LVal();
    };

    class AddExp : public Node {
    public:
        AddExp();
    };

    class MulExp : public Node {
    public:
        MulExp();
    };

    class RelExp : public Node {
    public:
        RelExp();
    };

    class EqExp : public Node {
    public:
        EqExp();
    };

    class LAndExp : public Node {
    public:
        LAndExp();
    };

    class LOrExp : public Node {
    public:
        LOrExp();
    };

    class UnaryExp : public Node {
    public:
        UnaryExp();
    };

    class UnaryOp : public Node {
    public:
        UnaryOp();
    };

    class PrimaryExp : public Node {
    public:
        PrimaryExp();
    };

    class Number : public Node {
    public:
        Number();
    };

    class ConstExp : public Node {
    public:
        ConstExp();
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
