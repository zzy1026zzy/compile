#pragma once
#include <string>
#include <unordered_map>
#include <ostream>
using namespace std;

namespace frontend {
    #define DELIMITER_TOKENS \
    X(AND, "&&")           \
    X(OR, "||")            \
    X(LEQ, "<=")           \
    X(GEQ, ">=")           \
    X(EQL, "==")           \
    X(NEQ, "!=")           \
                            \
    X(NOT, "!")            \
    X(PLUS, "+")           \
    X(MINU, "-")           \
    X(MULT, "*")           \
    X(DIV, "/")            \
    X(MOD, "%")            \
    X(LSS, "<")            \
    X(GRE, ">")            \
    X(SEMICN, ";")         \
    X(COMMA, ",")          \
    X(LPARENT, "(")        \
    X(RPARENT, ")")        \
    X(LBRACK, "[")         \
    X(RBRACK, "]")         \
    X(LBRACE, "{")         \
    X(RBRACE, "}")         \
    X(ASSIGN, "=")          \
    X(COLON, ":")           \
    X(SHR, ">>") 

    #define RESERVED_TOKENS     \
    X(CONSTTK, "const")       \
    X(INTTK, "int")           \
    X(CHARTK, "char")         \
    X(STATICTK, "static")     \
    X(BREAKTK, "break")       \
    X(CONTINUETK, "continue") \
    X(IFTK, "if")             \
    X(MAINTK, "main")         \
    X(ELSETK, "else")         \
    X(WHILETK, "while")        \
    X(RETURNTK, "return")     \
    X(VOIDTK, "void")         \
    X(PRINTFTK, "printf")  \
    X(SWITCHTK, "switch") \
    X(CASETK, "case") \
    X(DEFAULTTK, "default") \
    X(CINTK, "cin") 

    #define OTHER_TOKENS  \
    X(IDENFR, Ident)    \
    X(INTCON, IntConst) \
    X(STRCON, StringConst) \
    X(CHARCON, CharConst)

    // Token类型定义
    enum class TokenType {
    #define X(type, word) type,
        DELIMITER_TOKENS
        RESERVED_TOKENS
        OTHER_TOKENS
    #undef X
        EOFTK
    };

    // Token保留字表
    inline const unordered_map<string, TokenType> reservedWords = {
    #define X(type, word) {word, TokenType::type},
        RESERVED_TOKENS
    #undef X
    };

    // Token操作符表
    inline const unordered_map<string, TokenType> opWords = {
    #define X(type, word) {word, TokenType::type},
        DELIMITER_TOKENS
    #undef X
    };

    // 因为c++没有java的toString，需要重载输出符
    ostream& operator<<(ostream& os, TokenType type);

    class Token {
        public:
            Token(TokenType type, string word, int line);
            TokenType getType() const;
            const string& getWord() const;
            int getLine() const;

        private:
            TokenType type;
            string word;
            int line;
    };
}
