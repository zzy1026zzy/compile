#include <string>
#include <cstddef>
#include "token.hpp"

using namespace std;

namespace frontend {
    Token::Token(TokenType type, string word, int line)
        : type(type), word(move(word)), line(line){}

    TokenType Token::getType() const {
        return type;
    }
    const string& Token::getWord() const { 
        return word;
    }
    int Token::getLine() const {
        return line;
    }
}
