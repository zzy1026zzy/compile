#pragma once
#include <string>
#include <cstddef>
#include <vector>
#include "token.hpp"
#include "tokenTable.hpp"

using namespace std;

namespace frontend {
    class Lexer {
        public:
            Lexer(string source);
            void advance();
            char peek(int offset);
            void add_token(Token token);
            Token next_token();

            Token read_ident_or_key();
            Token read_number();
            Token read_char();
            Token read_string();
            Token read_op_or_delim();
            
            void skip_white();
            bool skip_comment();

        private:
            vector<Token> tokenList;
            string source;     //源程序字符串
            size_t curPos;     //当前字符串位置指针
            size_t lineNum;    //当前行号
            size_t len = source.size();
            bool is_line_comment;
            bool is_para_comment;
    };
}