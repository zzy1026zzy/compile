#pragma once
#include <string>
#include <cstddef>
#include "tokenTable.hpp"
using namespace std;

namespace frontend {
    class Token {
        public:
            Token(TokenType type, string word, size_t line);
            TokenType getType();
            const string& getWord();
            size_t getLine();

        private:
            TokenType type;
            string word;
            size_t line; 
    };
}