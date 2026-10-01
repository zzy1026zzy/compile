#include <iostream>
#include <fstream>
#include <string>
#include "frontend/lexer.hpp"

using namespace std;
using namespace frontend;

int main() {
    // 输入, 用istreambuf_iterator迭代器构造字符串
    ifstream input("./test/L1_lexer/testfile.txt");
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

    // 处理+输出
    ofstream output("./test/L1_lexer/lexer.txt");

    while(true) {
        Token curToken = lexer.next_token();
        if(curToken.getType() == TokenType::EOFTK) {
            break;
        }
        lexer.add_token(curToken);
        // cout << curToken.getWord();
        output << curToken.getType() << ' '
                << curToken.getWord() << '\n';
    }


    return 0;
}