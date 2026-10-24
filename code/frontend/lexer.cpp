#include <string>
#include <cstddef>
#include <unordered_map>
#include <ctype.h>
#include <iostream>
#include "lexer.hpp"

using namespace std;

namespace frontend {
    // public
    Lexer::Lexer(string source) 
        : source(move(source)),
        curPos(0),
        curTokenPos(0),
        lineNum(1),
        is_line_comment(false),
        is_para_comment(false) {
    }
    
    void Lexer::add_token(Token token) {
        tokenList.push_back(token);
    }

    void Lexer::scan_all() {
        while(true) {
            Token curToken = scan_token();
            add_token(curToken);
            if(curToken.getType() == TokenType::EOFTK) {
                break;
            }
            // cout << curToken.getWord();
        }
    }

    vector<Token> Lexer::get_tokenList() {
        return tokenList;
    }

    // private
    void Lexer::adv_char() {
        curPos++;
    }

    const char Lexer::peek_char(int offset) {
        if(curPos + offset < len) {
            return source[curPos+offset];
        }
        return '\0';
    }

    Token Lexer::scan_token() {
        // 反复跳过空白和注释
        while (true) {
            skip_white();
            if (!skip_comment() || curPos > len - 1) {
                break;
            }
        }
        skip_white();

        // 结尾判断
        if (curPos > len - 1) {
            return Token(TokenType::EOFTK, "", lineNum);
        }
        char c = peek_char(0);
        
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
        while(isspace(peek_char(0))) {
            if(peek_char(0) == '\n') {
                lineNum++;
                is_line_comment = false;
            }
            adv_char();
        }
    }

    bool Lexer::skip_comment() {
        // 已经在注释中的情况
        if(is_para_comment) {
            if(curPos + 1 < len && peek_char(0) == '*' && peek_char(1) == '/') {
                curPos += 2;
                is_para_comment = false;
            } 
            else {
                if (peek_char(0) == '\n') {
                    lineNum++;
                }
                adv_char();
            }
            return true;
        } 
        else if (is_line_comment) {
            if(peek_char(0) == '\n') {
                curPos += 1;
                lineNum++;
                is_line_comment = false;
            } 
            else {
                adv_char();
            }
            return true;
        }
        // 新进入注释的情况
        else if (curPos + 1 < len && peek_char(0) == '/' && peek_char(1) == '*') {
            curPos += 2;
            is_para_comment = true;
            return true;
        }
        else if (curPos + 1 < len && peek_char(0) == '/' && peek_char(1) == '/') {
            curPos += 2;
            is_line_comment = true;
            return true;
        }
        return false;
    }

    Token Lexer::read_ident_or_key() {
        string word;
        char c = peek_char(0);
        while (isdigit(c) || isalpha(c) || c == '_') {
            word += c;
            adv_char();
            c = peek_char(0);
        } 

        auto it = reservedWords.find(word);
        if(it != reservedWords.end()) {
            return Token(it->second, word, lineNum);
        }
        return Token(TokenType::IDENFR, word, lineNum);
    }

    Token Lexer::read_number() {
        string word;
        char c = peek_char(0);
        while (isdigit(c)) {
            word += c;
            adv_char();
            c = peek_char(0);
        } 
        return Token(TokenType::INTCON, word, lineNum);
    }

    Token Lexer::read_char() {
        string word;
        char c = peek_char(0);
        word += c; //read '
        adv_char();
        c = peek_char(0);
        if (c == '\\') {
            word += c;
            adv_char();
            c = peek_char(0);
        }
        word += c;
        adv_char();
        c = peek_char(0);
        word += c; //read '
        adv_char();
        return Token(TokenType::CHARCON, word, lineNum);
    }

    Token Lexer::read_string() {
        string word;
        char c = peek_char(0);
        word += c; //read "
        adv_char();
        while(c = peek_char(0)) {
            if(c == '"') {
                break;
            }
            if (c == '\\' && peek_char(1) == 'n') {
                word += c;
                adv_char();
                c = peek_char(0);
            }
            word += c;
            adv_char();
        }
        word += c; //read 
        adv_char();
        return Token(TokenType::STRCON, word, lineNum);
    }

    // 可能存在词法错误！
    Token Lexer::read_op_or_delim() {
        string word;
        char c = peek_char(0);
        word += c; 
        if ((c == '<' || c == '!' || c == '>' || c == '=') && peek_char(1) == '=') {
            adv_char();
            word += peek_char(0);
        }
        if ((c == '&' && peek_char(1) == '&') || (c == '|' && peek_char(1) == '|')) {
            adv_char();
            word += peek_char(0);
        }
        adv_char();

        auto it = opWords.find(word);
        if (it == opWords.end()) {
            if (word == "&") {
                Token errToken(TokenType::AND, word, lineNum);
                Errors.addError(lineNum, 'a'); // a类错误：⾮法符号
                return errToken;
            }
            if (word == "|") {
                Token errToken(TokenType::OR, word, lineNum);
                Errors.addError(lineNum, 'a'); // a类错误：⾮法符号
                return errToken;
            }
            return Token(TokenType::EOFTK, word, lineNum);
        }
        return Token(it->second, word, lineNum);
    }
    
}
