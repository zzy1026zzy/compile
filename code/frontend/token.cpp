#include <string>
#include <string_view>
#include <ostream>
#include <utility>
#include "token.hpp"
using namespace std;

namespace frontend {
    ostream& operator<<(ostream& os, TokenType type) {
        // 创建一个数组来实现type到string的映射
        // 宏定义可以将X(type, word)转化成"type",
        string_view type_toString[] = {
        #define X(type, word) #type,
            DELIMITER_TOKENS
            RESERVED_TOKENS
            OTHER_TOKENS
        #undef X
        };

        // 把枚举值转化成整数，可以用数组下标，要求顺序一致
        auto index = static_cast<int>(type);
        if(index < static_cast<int>(TokenType::EOFTK)) {
            os << type_toString[index];
        }
        return os;
    }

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
