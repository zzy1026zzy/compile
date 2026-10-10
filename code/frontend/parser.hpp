#pragma once
#include <string>
#include <cstddef>
#include <vector>
#include "lexer.hpp"
#include "ast.hpp"

using namespace std;

namespace frontend {
    class Parser {
    public:
        Parser(vector<Token> tokenlist);
        
        // 函数
        Nodeptr parseCompUnit();
        Nodeptr parseMainFuncDef();
        Nodeptr parseFuncDef();
        Nodeptr parseFuncFParams();
        Nodeptr parseFuncFParam();
        Nodeptr parseFuncRParams();
        
        // 声明
        Nodeptr parseDecl();
        Nodeptr parseConstDecl();
        Nodeptr parseConstDef();
        Nodeptr parseConstInitVal();
        Nodeptr parseVarDecl();
        Nodeptr parseVarDef();
        Nodeptr parseInitVal();

        // 语句和类型
        Nodeptr parseBlock();
        Nodeptr parseBlockItem();
        Nodeptr parseBType();
        Nodeptr parseFuncType();

        // 表达式
        Nodeptr parseStmt();
        Nodeptr parseCaseStmt();
        Nodeptr parseExp();
        Nodeptr parseCond();
        Nodeptr parseLVal();
        Nodeptr parsePrimaryExp();
        Nodeptr parseNumber();
        Nodeptr parseUnaryExp();
        Nodeptr parseUnaryOp();
        Nodeptr parseMulExp();
        Nodeptr parseAddExp();
        Nodeptr parseRelExp();
        Nodeptr parseEqExp();
        Nodeptr parseLAndExp();
        Nodeptr parseLOrExp();
        Nodeptr parseConstExp();

        // 叶节点
        Nodeptr parseToken(TokenType type);

    private:
        vector<Token> tokenlist;
        int tokenPos;
        int tokenLine;

    private:
        Token& peek(int offset = 0);
        Token advance();
        bool match(TokenType type, int offset = 0);
        Token expect(TokenType type);

        bool isFuncDef();
        bool isDecl();
        bool isBType(int offset = 0);
        bool isExpStart();
        bool isAssignStmt();
        bool isStmtStart();
    };
}
