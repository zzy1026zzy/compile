#include <iostream>
#include <fstream>
#include <string>
#include "frontend/lexer.hpp"

using namespace std;
using namespace frontend;

int main() {
    // 输入, 用istreambuf_iterator迭代器构造字符串
    ifstream input("testfile.txt");
    if(!input) {
        cerr << "read testfile.txt failed!";
        return 1;
    }
    string source(istreambuf_iterator<char>(input), 
        istreambuf_iterator<char>{}
    );
    //cout << source;

    // 构建lexer对象
    Lexer lexer(source);

    // 处理+输出(parser完成)
    // while(true) {
    //     Token curToken = lexer.scan_token();
    //     if(curToken.getType() == TokenType::EOFTK) {
    //         break;
    //     }
    //     lexer.add_token(curToken);
    //     // cout << curToken.getWord();
    // }

    // 判断是否有错误，没有错误完整输出
    if(!lexer.get_errTokenList().empty()) {
        ofstream output("error.txt");
        for(Token token : lexer.get_errTokenList())
        output << token.getLine() << " a\n";
    }
    else {
        ofstream output("lexer.txt");
        for(Token token : lexer.get_tokenList())
        output << token.getType() << ' ' << token.getWord() << '\n';
    }

    return 0;
}