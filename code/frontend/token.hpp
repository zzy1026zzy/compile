#pragma once
#include <string>
#include <cstddef>
#include "tokenTable.hpp"
using namespace std;

namespace frontend {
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
