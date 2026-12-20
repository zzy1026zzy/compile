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
        #define X(type, name) case NodeType::type: return os << #name;
            NODE_TYPES
        #undef X
        }
        return os << "UnknownNodeType";
    }

    // 叶节点
    TokenNode::TokenNode(Token token)
        : Node(NodeType::TOKEN_NODE), token(move(token)) {}

    const Token& TokenNode::getToken() const {
        return token;
    }
}
