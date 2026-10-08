#pragma once
#include <string>
#include <cstddef>
#include <vector>
#include "lexer.hpp"

using namespace std;

namespace frontend {
    class Parser {
    public:
        Parser(vector<Token> tokenlist);

    private:
        vector<Token> tokenlist;
        int tokenPos;

    private:
        const Token& peek(int offset) const;
        void advance();
        bool match(TokenType type);
    };
}