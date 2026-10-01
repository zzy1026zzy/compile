#include <string>
#include <cstddef>
#include <unordered_map>
#include <ctype.h>
#include "lexer.hpp"

using namespace std;

namespace frontend {
    Lexer::Lexer(string source) 
        : source(move(source)),
        curPos(0),
        lineNum(1),
        is_line_comment(false),
        is_para_comment(false) {
        
    }

    void Lexer::advance() {
        curPos++;
    }

    char Lexer::peek(int offset) {
        if(curPos + offset < len) {
            return source[curPos+offset];
        }
        return '\0';
    }

    void Lexer::add_token(Token token) {
        tokenList.push_back(token);
    }

    Token Lexer::next_token() {
        // 反复跳过空白和注释
        while (true) {
            skip_white();
            if (!skip_comment()) {
                break;
            }
        }
        skip_white();

        // 结尾判断
        if (curPos > len - 1) {
            return Token(TokenType::EOFTK, "", lineNum);
        }
        char c = peek(0);
        
        // 分拣到不同的token
        if(isalpha(c) || c == '_') {
            return read_ident_or_key();
        }
        else if(isdigit(c)) {
            return read_number();
        }
        else if(c == '\'') {
            return read_char();
        }
        else if(c == '"') {
            return read_string();
        }
        return read_op_or_delim();        
    }

    void Lexer::skip_white() {
        while(isspace(peek(0))) {
            if(peek(0) == '\n') {
                lineNum++;
                is_line_comment = false;
            }
            advance();
        }
    }

    bool Lexer::skip_comment() {
        // 已经在注释中的情况
        if(is_para_comment) {
            if(curPos + 1 < len && peek(0) == '*' && peek(1) == '/') {
                curPos += 2;
                is_para_comment = false;
                return false;
            }
            return true;
        } 
        else if (is_line_comment) {
            if(peek(0) == '\n') {
                curPos += 1;
                lineNum++;
                is_line_comment = false;
                return false;
            }
            if (peek(0) == '\0') {
                is_line_comment = false;
                return false;
            }
            return true;
        }
        // 新进入注释的情况
        else if (curPos + 1 < len && peek(0) == '/' && peek(1) == '*') {
            curPos += 2;
            is_para_comment = true;
            return true;
        }
        else if (curPos + 1 < len && peek(0) == '/' && peek(1) == '/') {
            curPos += 2;
            is_line_comment = true;
            return true;
        }
        return false;
    }

    Token Lexer::read_ident_or_key() {
        string word;
        char c = peek(0);
        while (isdigit(c) || isalpha(c) || c == '_') {
            word += c;
            advance();
            c = peek(0);
        } 

        auto it = reservedWords.find(word);
        if(it != reservedWords.end()) {
            return Token(it->second, word, lineNum);
        }
        return Token(TokenType::IDENFR, word, lineNum);
    }

    Token Lexer::read_number() {
        string word;
        char c = peek(0);
        while (isdigit(c)) {
            word += c;
            advance();
            c = peek(0);
        } 
        return Token(TokenType::INTCON, word, lineNum);
    }

    Token Lexer::read_char() {
        string word;
        char c = peek(0);
        word += c; //read '
        advance();
        c = peek(0);
        if (c == '\\') {
            word += c;
            advance();
            c = peek(0);
        }
        word += c;
        advance();
        c = peek(0);
        word += c; //read '
        advance();
        return Token(TokenType::CHARCON, word, lineNum);
    }

    Token Lexer::read_string() {
        string word;
        char c = peek(0);
        word += c; //read "
        advance();
        while(c = peek(0)) {
            if(c == '"') {
                break;
            }
            if (c == '\\' && peek(1) == 'n') {
                word += c;
                advance();
                c = peek(0);
            }
            word += c;
            advance();
        }
        word += c; //read 
        advance();
        return Token(TokenType::STRCON, word, lineNum);
    }

    // 可能存在词法错误！
    Token Lexer::read_op_or_delim() {
        string word;
        char c = peek(0);
        word += c; 
        if ((c == '<' || c == '!' || c == '>') && peek(1) == '=') {
            advance();
            word += peek(0);
        }
        if ((c == '&' && peek(1) == '&') || (c == '|' && peek(1) == '|')) {
            advance();
            word += peek(0);
        }
        advance();

        // 词法错误判断
        auto it = opWords.find(word);
        if (it == opWords.end()) {
            if (word == "&") {
                Token errToken(TokenType::AND, word, lineNum);
                errTokenList.push_back(errToken);
                return errToken;
            }
            if (word == "|") {
                Token errToken(TokenType::OR, word, lineNum);
                errTokenList.push_back(errToken);
                return errToken;
            }
            return Token(TokenType::EOFTK, word, lineNum);
        }
        return Token(it->second, word, lineNum);
    }

    vector<Token> Lexer::get_errTokenList() {
        return errTokenList;
    }

    vector<Token> Lexer::get_tokenList() {
        return tokenList;
    }
}
