#include <string>
#include <cstddef>
#include <unordered_map>
#include <ctype.h>
#include <iostream>
#include "ast.hpp"

using namespace std;

namespace frontend {
    // public
    Node::Node(NodeType type) 
        : type(type) {}

    NodeType Node::getType() const {
        return type;
    }
        
    void Node::addChild(Nodeptr child) {
        children.push_back(move(child));
    }
    
    const vector<Nodeptr>& Node::getChildren() const {
        return children;
    }

    void Node::output(ostream& os) const {
        for (const auto& child : children) {
            child->output(os);
        }
        if (type != NodeType::DECL &&
            type != NodeType::BTYPE &&
            type != NodeType::BLOCK_ITEM &&
            type != NodeType::TOKEN_NODE) {
            os << '<' << type << '>' << endl;
        }
    }

    void TokenNode::output(ostream& os) const {
        os << token.getType() << ' ' << token.getWord() << endl;
    }

    ostream& operator<<(ostream& os, NodeType type) {
        string_view type_toString[] = {
            "COMP_UNIT",
            "MAIN_FUNC_DEF",
            "FUNC_DEF",
            "FUNC_F_PARAMS",
            "FUNC_F_PARAM",
            "FUNC_R_PARAMS",

            "DECL",
            "CONST_DECL",
            "CONST_DEF",
            "CONST_INIT_VAL",
            "VAR_DECL",
            "VAR_DEF",
            "INIT_VAL",

            "BLOCK",
            "BLOCK_ITEM",
            "BTYPE",
            "FUNC_TYPE",

            "STMT",
            "CASE_STMT",
            "EXP",
            "COND",
            "LVAL",
            "PRIMARY_EXP",
            "NUMBER",
            "UNARY_EXP",
            "UNARY_OP",
            "MUL_EXP",
            "ADD_EXP",
            "REL_EXP",
            "EQ_EXP",
            "LAND_EXP",
            "LOR_EXP",
            "CONST_EXP",
            "TOKEN_NODE"
        };
        
        // 把枚举值转化成整数，可以用数组下标，要求顺序一致
        auto index = static_cast<int>(type);
        os << type_toString[index];
        return os;
    }

    // 函数
    CompUnit::CompUnit()
        : Node(NodeType::COMP_UNIT) {}
    
    MainFuncDef::MainFuncDef()
        : Node(NodeType::MAIN_FUNC_DEF) {}

    FuncDef::FuncDef()
        : Node(NodeType::FUNC_DEF) {}

    FuncFParams::FuncFParams()
        : Node(NodeType::FUNC_F_PARAMS) {}

    FuncFParam::FuncFParam()
        : Node(NodeType::FUNC_F_PARAM) {}

    FuncRParams::FuncRParams()
        : Node(NodeType::FUNC_R_PARAMS) {}
    
    // 声明
    Decl::Decl()
        : Node(NodeType::DECL) {}

    ConstDecl::ConstDecl()
        : Node(NodeType::CONST_DECL) {}

    ConstDef::ConstDef()
        : Node(NodeType::CONST_DEF) {}

    ConstInitVal::ConstInitVal()
        : Node(NodeType::CONST_INIT_VAL) {}

    VarDecl::VarDecl()
        : Node(NodeType::VAR_DECL) {}

    VarDef::VarDef()
        : Node(NodeType::VAR_DEF) {}

    InitVal::InitVal()
        : Node(NodeType::INIT_VAL) {}

    // 语句和类型
    Block::Block()
        : Node(NodeType::BLOCK) {}

    BlockItem::BlockItem()
        : Node(NodeType::BLOCK_ITEM) {}

    BType::BType()
        : Node(NodeType::BTYPE) {}

    FuncType::FuncType()
        : Node(NodeType::FUNC_TYPE) {}

    // 表达式
    Stmt::Stmt()
        : Node(NodeType::STMT) {}

    CaseStmt::CaseStmt()
        : Node(NodeType::CASE_STMT) {}

    Exp::Exp()
        : Node(NodeType::EXP) {}

    Cond::Cond()
        : Node(NodeType::COND) {}

    LVal::LVal()
        : Node(NodeType::LVAL) {}

    AddExp::AddExp()
        : Node(NodeType::ADD_EXP) {}

    MulExp::MulExp()
        : Node(NodeType::MUL_EXP) {}

    RelExp::RelExp()
        : Node(NodeType::REL_EXP) {}

    EqExp::EqExp()
        : Node(NodeType::EQ_EXP) {}

    LAndExp::LAndExp()
        : Node(NodeType::LAND_EXP) {}

    LOrExp::LOrExp()
        : Node(NodeType::LOR_EXP) {}

    UnaryExp::UnaryExp()
        : Node(NodeType::UNARY_EXP) {}

    UnaryOp::UnaryOp()
        : Node(NodeType::UNARY_OP) {}

    PrimaryExp::PrimaryExp()
        : Node(NodeType::PRIMARY_EXP) {}

    Number::Number()
        : Node(NodeType::NUMBER) {}

    ConstExp::ConstExp()
        : Node(NodeType::CONST_EXP) {}

    // 叶节点
    TokenNode::TokenNode(Token token)
        : Node(NodeType::TOKEN_NODE), token(move(token)) {}

    const Token& TokenNode::getToken() const {
        return token;
    }
}
