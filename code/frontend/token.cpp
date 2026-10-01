#include <string>
#include <cstddef>
#include "token.hpp"

using namespace std;

namespace frontend {
    Token::Token(TokenType type, string word, size_t line)
        : type(type), word(move(word)), line(line){}

    TokenType Token::getType() {
        return type;
    }
    const string& Token::getWord() { 
        return word;
    }
    size_t Token::getLine() {
        return line;
    }
}