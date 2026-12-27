#include <string>
#include <unordered_map>
#include <iostream>
#include "parser.hpp"
#include "error.hpp"

using namespace std;

namespace frontend {
    // public
    Parser::Parser(vector<Token> tokenlist)
        : tokenlist(move(tokenlist)),
        tokenPos(0),
        tokenLine(1) {
    }

    Token& Parser::peek(int offset) {
        int target = tokenPos + offset;
        if(target < 0 || target >= tokenlist.size()) {
            return tokenlist.back();
        }
        return tokenlist[target];
    }

    Token Parser::advance() {
        Token& curToken = peek();
        if(curToken.getType() != TokenType::EOFTK) {
            tokenPos++;
        }
        tokenLine = curToken.getLine(); //用于错误处理行号
        return curToken;
    }

    bool Parser::match(TokenType type, int offset) {
        return peek(offset).getType() == type; 
    }

    Token Parser::expect(TokenType type) {
        if(match(type)) {
            return advance();
        }
        
        else if(type == TokenType::SEMICN) {
            Errors.addError(tokenLine, 'i');  // i类错误：缺少分号
            return Token(TokenType::SEMICN, ";", peek().getLine());
        }
        else if(type == TokenType::RPARENT) {
            Errors.addError(tokenLine, 'j');  // j类错误：缺少右⼩括号')'
            return Token(TokenType::RPARENT, ")", peek().getLine());
        }
        else if(type == TokenType::RBRACK) {
            Errors.addError(tokenLine, 'k');  // k类错误：缺少右中括号']'
            return Token(TokenType::RBRACK, "]", peek().getLine());
        }

        throw runtime_error("unexpected token in Parser::expect");
    }

    // --------------- 几个判断函数 ---------------
    // 判断是否是普通函数定义。
    bool Parser::isFuncDef() {
        if (match(TokenType::INTTK, 0) &&
            match(TokenType::MAINTK, 1)) {
            return false;
        }

        bool start = 
            match(TokenType::INTTK, 0) ||
            match(TokenType::CHARTK, 0) ||
            match(TokenType::VOIDTK, 0);
        return start && 
            match(TokenType::IDENFR, 1) && 
            match(TokenType::LPARENT, 2);
    }

    // fix：判断是否是声明，向后检查缺少分号会误判
    bool Parser::isDecl() {
        if (match(TokenType::CONSTTK) || match(TokenType::STATICTK)) {
            return true;
        }

        if (!isBType() || isFuncDef() ||
            match(TokenType::INTTK) && match(TokenType::MAINTK, 1)) {
            return false;
        }

        return true;
    }

    bool Parser::isBType(int offset) {
        return match(TokenType::INTTK, offset) || match(TokenType::CHARTK, offset);
    }

    bool Parser::isExpStart() {
        return match(TokenType::IDENFR) || match(TokenType::LPARENT) ||
            match(TokenType::INTCON) || match(TokenType::CHARCON) ||
            match(TokenType::PLUS) || match(TokenType::MINU) || match(TokenType::NOT);
    }

    // feat：判断是否是赋值语句, 需要注意数组右括号遗漏
    bool Parser::isAssignStmt() {
        int pos = 1;
        if (!match(TokenType::IDENFR)) return false;

        if (match(TokenType::LBRACK, pos)) {
            int depth = 1;
            ++pos;
            while (depth > 0 && !match(TokenType::EOFTK, pos)) {
                if (match(TokenType::LBRACK, pos)) {
                    ++depth;
                } else if (match(TokenType::RBRACK, pos)) {
                    --depth;
                } else if (match(TokenType::ASSIGN, pos) || match(TokenType::SEMICN, pos)) {
                    return match(TokenType::ASSIGN, pos);
                }
                ++pos;
            }
            if (depth != 0) return false;
        }

        return match(TokenType::ASSIGN, pos);
    }

    bool Parser::isStmtStart() {
        return match(TokenType::LBRACE) || match(TokenType::IFTK) ||
            match(TokenType::WHILETK) || match(TokenType::SWITCHTK) ||
            match(TokenType::BREAKTK) || match(TokenType::CONTINUETK) ||
            match(TokenType::RETURNTK) || match(TokenType::PRINTFTK) ||
            match(TokenType::ELSETK) || match(TokenType::CASETK) ||
            match(TokenType::DEFAULTTK) || match(TokenType::FORTK);
    }

    // --------------- 核心解析部分 ---------------
    // 函数
    Nodeptr Parser::parseCompUnit() {
        auto node = make_unique<Node>(NodeType::COMP_UNIT);
        // isDecl
        while (isDecl()) {
            node->addChild(parseDecl());
        }
        // isFuncDef
        while (isFuncDef()) {
            node->addChild(parseFuncDef());
        }

        node->addChild(parseMainFuncDef());
        return node;
    }

    Nodeptr Parser::parseMainFuncDef() {
        auto node = make_unique<Node>(NodeType::MAIN_FUNC_DEF);
        node->addChild(parseToken(TokenType::INTTK));
        node->addChild(parseToken(TokenType::MAINTK));
        node->addChild(parseToken(TokenType::LPARENT));
        node->addChild(parseToken(TokenType::RPARENT));  
        node->addChild(parseBlock());
              
        return node;
    }

    Nodeptr Parser::parseFuncDef() {
        auto node = make_unique<Node>(NodeType::FUNC_DEF);
        node->addChild(parseFuncType());
        node->addChild(parseToken(TokenType::IDENFR));
        node->addChild(parseToken(TokenType::LPARENT));
        // 函数参数表
        if(isBType()) {
            node->addChild(parseFuncFParams());
        }
        node->addChild(parseToken(TokenType::RPARENT));
        node->addChild(parseBlock());
        return node;
    }

    Nodeptr Parser::parseFuncFParams() {
        auto node = make_unique<Node>(NodeType::FUNC_F_PARAMS);
        node->addChild(parseFuncFParam());
        while(match(TokenType::COMMA)) {
            node->addChild(parseToken(TokenType::COMMA));
            node->addChild(parseFuncFParam());
        }
        return node;
    }

    Nodeptr Parser::parseFuncFParam() {
        auto node = make_unique<Node>(NodeType::FUNC_F_PARAM);
        node->addChild(parseBType());
        node->addChild(parseToken(TokenType::IDENFR));

        // 是否是一维数组
        if(match(TokenType::LBRACK)) {
            node->addChild(parseToken(TokenType::LBRACK));
            node->addChild(parseToken(TokenType::RBRACK));
        }
        return node;
    }

    Nodeptr Parser::parseFuncRParams() {
        auto node = make_unique<Node>(NodeType::FUNC_R_PARAMS);
        node->addChild(parseExp());
        while(match(TokenType::COMMA)) {
            node->addChild(parseToken(TokenType::COMMA));
            node->addChild(parseExp());
        }
        return node;
    }

    // 声明
    Nodeptr Parser::parseDecl() {
        auto node = make_unique<Node>(NodeType::DECL);
        if(match(TokenType::CONSTTK)) {
            node->addChild(parseConstDecl());
        } 
        else {
            node->addChild(parseVarDecl());
        }
        return node;
    }

    Nodeptr Parser::parseConstDecl() {
        auto node = make_unique<Node>(NodeType::CONST_DECL);
        node->addChild(parseToken(TokenType::CONSTTK));
        node->addChild(parseBType());
        node->addChild(parseConstDef());
        // 多次匹配
        while(match(TokenType::COMMA)) {
            node->addChild(parseToken(TokenType::COMMA));
            node->addChild(parseConstDef());
        }
        node->addChild(parseToken(TokenType::SEMICN));
        return node;
    }

    Nodeptr Parser::parseConstDef() {
        auto node = make_unique<Node>(NodeType::CONST_DEF);
        node->addChild(parseToken(TokenType::IDENFR));
        // 是否是一维数组（内部是常量）
        if(match(TokenType::LBRACK)) {
            node->addChild(parseToken(TokenType::LBRACK));
            node->addChild(parseConstExp());
            node->addChild(parseToken(TokenType::RBRACK));  
        }
        node->addChild(parseToken(TokenType::ASSIGN));
        node->addChild(parseConstInitVal());
        return node;
    }

    Nodeptr Parser::parseConstInitVal() {
        auto node = make_unique<Node>(NodeType::CONST_INIT_VAL);
        if(match(TokenType::STRCON)) {
            node->addChild(parseToken(TokenType::STRCON));
        }
        else if(!match(TokenType::LBRACE)) {
            node->addChild(parseConstExp());
        }
        else {
            node->addChild(parseToken(TokenType::LBRACE));
            // 多次匹配常量
            if(!match(TokenType::RBRACE)) {
                node->addChild(parseConstExp());
                while(match(TokenType::COMMA)) {
                    node->addChild(parseToken(TokenType::COMMA));
                    node->addChild(parseConstExp());
                }
            }
            node->addChild(parseToken(TokenType::RBRACE));
        }
        return node;
    }

    Nodeptr Parser::parseVarDecl() {
        auto node = make_unique<Node>(NodeType::VAR_DECL);
        if(match(TokenType::STATICTK)) {
            node->addChild(parseToken(TokenType::STATICTK));
        }
        node->addChild(parseBType());
        node->addChild(parseVarDef());
        // 多次匹配
        while(match(TokenType::COMMA)) {
            node->addChild(parseToken(TokenType::COMMA));
            node->addChild(parseVarDef());
        }
        node->addChild(parseToken(TokenType::SEMICN));
        return node;
    }

    Nodeptr Parser::parseVarDef() {
        auto node = make_unique<Node>(NodeType::VAR_DEF);
        node->addChild(parseToken(TokenType::IDENFR));
        // 是否是一维数组
        if(match(TokenType::LBRACK)) {
            node->addChild(parseToken(TokenType::LBRACK));
            node->addChild(parseConstExp());
            node->addChild(parseToken(TokenType::RBRACK));
        }
        // 是否有初始化值
        if(match(TokenType::ASSIGN)) {
            node->addChild(parseToken(TokenType::ASSIGN));
            node->addChild(parseInitVal());
        }
        return node;
    }

    Nodeptr Parser::parseInitVal() {
        auto node = make_unique<Node>(NodeType::INIT_VAL);
        if(match(TokenType::STRCON)) {
            node->addChild(parseToken(TokenType::STRCON));
        }
        else if(!match(TokenType::LBRACE)) {
            node->addChild(parseExp());
        }
        else {
            node->addChild(parseToken(TokenType::LBRACE));
            // 多次匹配
            if(!match(TokenType::RBRACE)) {
                node->addChild(parseExp());
                while(match(TokenType::COMMA)) {
                    node->addChild(parseToken(TokenType::COMMA));
                    node->addChild(parseExp());
                }
            }
            node->addChild(parseToken(TokenType::RBRACE));
        }
        return node;
    }

    // 语句和类型
    Nodeptr Parser::parseBlock() {
        auto node = make_unique<Node>(NodeType::BLOCK);
        node->addChild(parseToken(TokenType::LBRACE));
        while(!match(TokenType::RBRACE) && !match(TokenType::EOFTK)) {
            node->addChild(parseBlockItem());
        }
        node->addChild(parseToken(TokenType::RBRACE));
        return node;
    }

    Nodeptr Parser::parseBlockItem() {
        auto node = make_unique<Node>(NodeType::BLOCK_ITEM);
        if (isDecl()) {
            node->addChild(parseDecl());
        } 
        else {
            node->addChild(parseStmt());
        }
        return node;
    }

    Nodeptr Parser::parseBType() {
        // int char
        auto node = make_unique<Node>(NodeType::BTYPE);
        node->addChild(parseToken(peek(0).getType()));
        return node;
    }

    Nodeptr Parser::parseFuncType() {
        // int char void
        auto node = make_unique<Node>(NodeType::FUNC_TYPE);
        node->addChild(parseToken(peek(0).getType()));
        return node;
    }

    // Stmt系列
    Nodeptr Parser::parseStmt() {
        if(isAssignStmt()) { // LVal = Exp ;
            return parseAssignStmt();
        }
        else if(match(TokenType::LBRACE)) {
            auto node = make_unique<Node>(NodeType::STMT);
            node->addChild(parseBlock()); // Block
            return node;
        }
        else if(match(TokenType::IFTK)) {
            return parseIfStmt();
        }
        else if(match(TokenType::WHILETK)) {
            return parseWhileStmt();
        }
        else if(match(TokenType::SWITCHTK)) {
            return parseSwitchStmt();
        }
        // Stmt → 'break' ';' | 'continue' ';'
        else if(match(TokenType::BREAKTK) || match(TokenType::CONTINUETK)) {
            auto node = make_unique<Node>(NodeType::STMT);
            node->addChild(parseToken(peek(0).getType()));
            node->addChild(parseToken(TokenType::SEMICN));
            return node;
        }
        else if(match(TokenType::RETURNTK)) {
            return parseReturnStmt();
        }
        else if(match(TokenType::PRINTFTK)) {
            return parsePrintfStmt();
        }
        else if(match(TokenType::FORTK)) {
            return parseFor();
        }

        // Stmt → [Exp] ';'
        auto node = make_unique<Node>(NodeType::STMT);
        if(match(TokenType::SEMICN)) {
            node->addChild(parseToken(TokenType::SEMICN)); // 空语句
        }
        else {
            node->addChild(parseExp()); // Exp
            node->addChild(parseToken(TokenType::SEMICN));
        }
        return node;
    }

    // Stmt → 'for' '(' [ForStmt] ';' [Cond] ';' [ForStmt] ')' Stmt
    Nodeptr Parser::parseFor() {
        auto node = make_unique<Node>(NodeType::STMT);
        node->addChild(parseToken(TokenType::FORTK));
        node->addChild(parseToken(TokenType::LPARENT));

        if(isAssignStmt()) { // LVal = Exp ;
            node->addChild(parseForStmt());
        }
        node->addChild(parseToken(TokenType::SEMICN));

        if(isExpStart() && !isAssignStmt()) {
            node->addChild(parseCond());
        }
        node->addChild(parseToken(TokenType::SEMICN));

        if(isAssignStmt()) { // LVal = Exp ;
            node->addChild(parseForStmt());
        }
        node->addChild(parseToken(TokenType::RPARENT));
        node->addChild(parseStmt());
        
        return node;
    }

    Nodeptr Parser::parseForStmt() {
        auto node = make_unique<Node>(NodeType::FOR_STMT);
        node->addChild(parseLVal());
        node->addChild(parseToken(TokenType::ASSIGN));
        node->addChild(parseExp());
        return node;
    }

    // Stmt → LVal '=' Exp ';'
    Nodeptr Parser::parseAssignStmt() {
        auto node = make_unique<Node>(NodeType::STMT);
        node->addChild(parseLVal());
        node->addChild(parseToken(TokenType::ASSIGN));
        node->addChild(parseExp());
        node->addChild(parseToken(TokenType::SEMICN));
        return node;
    }

    // Stmt → 'if' '(' Cond ')' Stmt [ 'else' Stmt ]
    Nodeptr Parser::parseIfStmt() {
        auto node = make_unique<Node>(NodeType::STMT);
        node->addChild(parseToken(TokenType::IFTK));
        node->addChild(parseToken(TokenType::LPARENT));
        node->addChild(parseCond());
        node->addChild(parseToken(TokenType::RPARENT));
        node->addChild(parseStmt());
        if(match(TokenType::ELSETK)) {
            node->addChild(parseToken(TokenType::ELSETK));
            node->addChild(parseStmt());
        }
        return node;
    }

    // Stmt → 'while' '(' Cond ')' Stmt
    Nodeptr Parser::parseWhileStmt() {
        auto node = make_unique<Node>(NodeType::STMT);
        node->addChild(parseToken(TokenType::WHILETK));
        node->addChild(parseToken(TokenType::LPARENT));
        node->addChild(parseCond());
        node->addChild(parseToken(TokenType::RPARENT));
        node->addChild(parseStmt());
        return node;
    }

    // Stmt → 'switch' '(' Exp ')' '{' { CaseStmt } '}'
    Nodeptr Parser::parseSwitchStmt() {
        auto node = make_unique<Node>(NodeType::STMT);
        node->addChild(parseToken(TokenType::SWITCHTK));
        node->addChild(parseToken(TokenType::LPARENT));
        node->addChild(parseExp());
        node->addChild(parseToken(TokenType::RPARENT));
        node->addChild(parseToken(TokenType::LBRACE));
        while(match(TokenType::CASETK) || match(TokenType::DEFAULTTK)) {
            node->addChild(parseCaseStmt());
        }
        node->addChild(parseToken(TokenType::RBRACE));
        return node;
    }

    // Stmt → 'return' [Exp] ';'
    Nodeptr Parser::parseReturnStmt() {
        auto node = make_unique<Node>(NodeType::STMT);
        node->addChild(parseToken(TokenType::RETURNTK));
        if(!match(TokenType::SEMICN) && !match(TokenType::RBRACE) &&
           !match(TokenType::EOFTK) && !isAssignStmt() && !isStmtStart()) {
            node->addChild(parseExp());
        }
        node->addChild(parseToken(TokenType::SEMICN));
        return node;
    }

    // Stmt → 'printf' '(' StringConst { ',' Exp } ')' ';'
    Nodeptr Parser::parsePrintfStmt() {
        auto node = make_unique<Node>(NodeType::STMT);
        node->addChild(parseToken(TokenType::PRINTFTK));
        node->addChild(parseToken(TokenType::LPARENT));
        node->addChild(parseToken(TokenType::STRCON));
        while(match(TokenType::COMMA)) {
            node->addChild(parseToken(TokenType::COMMA));
            node->addChild(parseExp());
        }
        node->addChild(parseToken(TokenType::RPARENT));
        node->addChild(parseToken(TokenType::SEMICN));
        return node;
    }

    Nodeptr Parser::parseCaseStmt() {
        auto node = make_unique<Node>(NodeType::CASE_STMT);
        if(match(TokenType::CASETK)) {
            node->addChild(parseToken(TokenType::CASETK));
            node->addChild(parseNumber());
            node->addChild(parseToken(TokenType::COLON));
            while(!match(TokenType::CASETK) && !match(TokenType::DEFAULTTK) && !match(TokenType::RBRACE)) {
                node->addChild(parseStmt());
            }
        }
        else if(match(TokenType::DEFAULTTK)) {
            node->addChild(parseToken(TokenType::DEFAULTTK));
            node->addChild(parseToken(TokenType::COLON));
            while(!match(TokenType::CASETK) && !match(TokenType::DEFAULTTK) && !match(TokenType::RBRACE)) {
                node->addChild(parseStmt());
            }
        }
        return node;
    }

    // 表达式
    Nodeptr Parser::parseExp() {
        auto node = make_unique<Node>(NodeType::EXP);
        node->addChild(parseAddExp());
        return node;
    }

    Nodeptr Parser::parseCond() {
        auto node = make_unique<Node>(NodeType::COND);
        node->addChild(parseLOrExp());
        return node;
    }

    Nodeptr Parser::parseLVal() {
        auto node = make_unique<Node>(NodeType::LVAL);
        node->addChild(parseToken(TokenType::IDENFR));
        if(match(TokenType::LBRACK)) {
            node->addChild(parseToken(TokenType::LBRACK));
            node->addChild(parseExp());
            node->addChild(parseToken(TokenType::RBRACK));
        }
        return node;
    }

    Nodeptr Parser::parsePrimaryExp() {
        auto node = make_unique<Node>(NodeType::PRIMARY_EXP);
        if(match(TokenType::LPARENT)) {
            node->addChild(parseToken(TokenType::LPARENT));
            node->addChild(parseExp());
            node->addChild(parseToken(TokenType::RPARENT));
            return node;
        }
        else if(match(TokenType::IDENFR)) {
            node->addChild(parseLVal());
        }
        else {
            node->addChild(parseNumber());
        }
        return node;
    }

    Nodeptr Parser::parseNumber() {
        auto node = make_unique<Node>(NodeType::NUMBER);
        if (match(TokenType::INTCON)) {
            node->addChild(parseToken(TokenType::INTCON));
        } 
        else if (match(TokenType::CHARCON)) {
            node->addChild(parseToken(TokenType::CHARCON));
        } 
        else {
            throw runtime_error("expected integer or character constant");
        }
        return node;
    }

    Nodeptr Parser::parseUnaryExp() {
        auto node = make_unique<Node>(NodeType::UNARY_EXP);
        //'(' BType ')' UnaryExp
        if(match(TokenType::LPARENT) && isBType(1)) {
            node->addChild(parseToken(TokenType::LPARENT));
            node->addChild(parseBType());
            node->addChild(parseToken(TokenType::RPARENT));
            node->addChild(parseUnaryExp());
        }
        // Ident '(' [FuncRParams] ')'
        else if(match(TokenType::IDENFR) && match(TokenType::LPARENT, 1)) {
            node->addChild(parseToken(TokenType::IDENFR));
            node->addChild(parseToken(TokenType::LPARENT));
            if(isExpStart()) {
                node->addChild(parseFuncRParams());
            }
            node->addChild(parseToken(TokenType::RPARENT));
        }
        // UnaryOp UnaryExp，其中UnaryOp → '+' | '−' | '!'
        else if(match(TokenType::PLUS) || match(TokenType::MINU) || match(TokenType::NOT)) {
            node->addChild(parseUnaryOp());
            node->addChild(parseUnaryExp());
        }
        // PrimaryExp
        else {
            node->addChild(parsePrimaryExp());
        }
        return node;
    }

    Nodeptr Parser::parseUnaryOp() {
        auto node = make_unique<Node>(NodeType::UNARY_OP);
        node->addChild(parseToken(peek(0).getType()));
        return node;
    }

    Nodeptr Parser::parseMulExp() {
        auto node = make_unique<Node>(NodeType::MUL_EXP);
        node->addChild(parseUnaryExp());
        while(match(TokenType::MULT) || match(TokenType::DIV) || match(TokenType::MOD)) {
            node->addChild(parseToken(peek(0).getType()));
            node->addChild(parseUnaryExp());
        }
        return node;
    }

    Nodeptr Parser::parseAddExp() {
        auto node = make_unique<Node>(NodeType::ADD_EXP);
        node->addChild(parseMulExp());
        while(match(TokenType::PLUS) || match(TokenType::MINU)) {
            node->addChild(parseToken(peek(0).getType()));
            node->addChild(parseMulExp());
        }
        return node;
    }

    Nodeptr Parser::parseRelExp() {
        auto node = make_unique<Node>(NodeType::REL_EXP);
        node->addChild(parseAddExp());
        while(match(TokenType::LSS) || match(TokenType::LEQ) || match(TokenType::GRE) || match(TokenType::GEQ)) {
            node->addChild(parseToken(peek(0).getType()));
            node->addChild(parseAddExp());
        }
        return node;
    }

    Nodeptr Parser::parseEqExp() {
        auto node = make_unique<Node>(NodeType::EQ_EXP);
        node->addChild(parseRelExp());
        while(match(TokenType::EQL) || match(TokenType::NEQ)) {
            node->addChild(parseToken(peek(0).getType()));
            node->addChild(parseRelExp());
        }
        return node;
    }

    Nodeptr Parser::parseLAndExp() {
        auto node = make_unique<Node>(NodeType::LAND_EXP);
        node->addChild(parseEqExp());
        while(match(TokenType::AND)) {
            node->addChild(parseToken(TokenType::AND));
            node->addChild(parseEqExp());
        }
        return node;
    }

    Nodeptr Parser::parseLOrExp() {
        auto node = make_unique<Node>(NodeType::LOR_EXP);
        node->addChild(parseLAndExp());
        while(match(TokenType::OR)) {
            node->addChild(parseToken(TokenType::OR));
            node->addChild(parseLAndExp());
        }
        return node;
    }

    Nodeptr Parser::parseConstExp() {
        auto node = make_unique<Node>(NodeType::CONST_EXP);
        node->addChild(parseAddExp());
        return node;
    }

    // 叶节点，将expect返回的token封装成TokenNode
    Nodeptr Parser::parseToken(TokenType type) {
        return make_unique<TokenNode>(expect(type));
    }
}
