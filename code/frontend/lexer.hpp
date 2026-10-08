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
            void scan_all();
            const Token peek_token(int offset);

            vector<Token> get_errTokenList();
            vector<Token> get_tokenList();

        private:
            vector<Token> tokenList;
            vector<Token> errTokenList; //新增：添加错误的token追踪
            string source;     //源程序字符串
            int curPos;     //当前字符串位置指针
            int curTokenPos;
            int lineNum;    //当前行号
            int len = source.size();
            bool is_line_comment;
            bool is_para_comment;

        private:
            void adv_char();
            const char peek_char(int offset);
            Token scan_token();
            void add_token(Token token);

            Token read_ident_or_key();
            Token read_number();
            Token read_char();
            Token read_string();
            Token read_op_or_delim();
            void skip_white();
            bool skip_comment();
    };
}