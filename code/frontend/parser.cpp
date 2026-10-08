#include <string>
#include <cstddef>
#include <unordered_map>
#include <ctype.h>
#include <iostream>
#include "parser.hpp"

using namespace std;

namespace frontend {
    // public
    Parser::Parser(vector<Token> tokenlist)
        : tokenlist(move(tokenlist)),
        tokenPos(0) {
    }

    const Token& Parser::peek(int offset) const {
        int target = tokenPos + offset;
        if(target < 0 || target >= tokenlist.size()) {
            return tokenlist.back();
        }
        return tokenlist[target];
    }

    void Parser::advance() {
        tokenPos++;
    }

    bool Parser::match(TokenType type) {
        return const_cast<Token&>(peek(0)).getType() == type;
    }
    
}
