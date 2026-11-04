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

    Node& Node::getChild(int index) {
        if(index < 0 || index >= children.size()) {
            throw runtime_error("Index out of bounds in Node::getChild");
        }
        return *children[index];
    }
    const Node& Node::getChild(int index) const {
        if(index < 0 || index >= children.size()) {
            throw runtime_error("Index out of bounds in Node::getChild");
        }
        return *children[index];
    }

    Token Node::node2token() const {
        if(type != NodeType::TOKEN_NODE) {
            return Token(TokenType::EOFTK, "", -1); // Return an invalid token
        }
        const TokenNode& tokenNode = static_cast<const TokenNode&>(*this);
        return tokenNode.getToken();
    }

    void Node::output(ostream& os) const {
        bool recur = type == NodeType::MUL_EXP || type == NodeType::ADD_EXP ||
                     type == NodeType::REL_EXP || type == NodeType::EQ_EXP ||
                     type == NodeType::LAND_EXP || type == NodeType::LOR_EXP;

        for (const auto& child : children) {
            child->output(os);
            if (recur && child->getType() != NodeType::TOKEN_NODE) {
                os << '<' << type << '>' << endl;
            }
        }

        if (recur) return;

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

    // fix: 将 NodeType 输出名称改为文法要求的大小写形式
    ostream& operator<<(ostream& os, NodeType type) {
        switch (type) {
            case NodeType::COMP_UNIT:      return os << "CompUnit";
            case NodeType::MAIN_FUNC_DEF:  return os << "MainFuncDef";
            case NodeType::FUNC_DEF:       return os << "FuncDef";
            case NodeType::FUNC_F_PARAMS:  return os << "FuncFParams";
            case NodeType::FUNC_F_PARAM:   return os << "FuncFParam";
            case NodeType::FUNC_R_PARAMS:  return os << "FuncRParams";
            case NodeType::DECL:           return os << "Decl";
            case NodeType::CONST_DECL:     return os << "ConstDecl";
            case NodeType::CONST_DEF:      return os << "ConstDef";
            case NodeType::CONST_INIT_VAL: return os << "ConstInitVal";
            case NodeType::VAR_DECL:       return os << "VarDecl";
            case NodeType::VAR_DEF:        return os << "VarDef";
            case NodeType::INIT_VAL:       return os << "InitVal";
            case NodeType::BLOCK:          return os << "Block";
            case NodeType::BLOCK_ITEM:     return os << "BlockItem";
            case NodeType::BTYPE:          return os << "BType";
            case NodeType::FUNC_TYPE:      return os << "FuncType";
            case NodeType::STMT:           return os << "Stmt";
            case NodeType::CASE_STMT:      return os << "CaseStmt";
            case NodeType::EXP:            return os << "Exp";
            case NodeType::COND:           return os << "Cond";
            case NodeType::LVAL:           return os << "LVal";
            case NodeType::PRIMARY_EXP:    return os << "PrimaryExp";
            case NodeType::NUMBER:         return os << "Number";
            case NodeType::UNARY_EXP:      return os << "UnaryExp";
            case NodeType::UNARY_OP:       return os << "UnaryOp";
            case NodeType::MUL_EXP:        return os << "MulExp";
            case NodeType::ADD_EXP:        return os << "AddExp";
            case NodeType::REL_EXP:        return os << "RelExp";
            case NodeType::EQ_EXP:         return os << "EqExp";
            case NodeType::LAND_EXP:       return os << "LAndExp";
            case NodeType::LOR_EXP:        return os << "LOrExp";
            case NodeType::CONST_EXP:      return os << "ConstExp";
            case NodeType::TOKEN_NODE:     return os << "TokenNode";
        }

        return os << "UnknownNodeType";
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
