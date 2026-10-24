#include <iostream>
#include <fstream>
#include <string>
#include <algorithm>
#include "frontend/parser.hpp"
#include "midend/smeAnalyzer.hpp"
#include "error.hpp"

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

    // 构建lexer和parser，完成ast构建
    Lexer lexer(source);
    lexer.scan_all();

    vector<Token> tokenList = lexer.get_tokenList();
    Parser parser(tokenList);
    Nodeptr ast = parser.parseCompUnit();
    shared_ptr<midend::SymbolList> symbolList = nullptr;
    midend::SemAnalyser semAnalyser(symbolList);

    // 完成语义分析
    semAnalyser.analyze(*ast);

    // 选择错误输出 or 正确输出
    if(Errors.hasErrors()) {
        ofstream output("error.txt");
        auto errors = Errors.getErrors();

        // fix: 添加按行号稳定排序
        stable_sort(errors.begin(), errors.end(), [](const Error& left, const Error& right) {
            return left.getLineNum() < right.getLineNum();
        });
        
        for (const auto& error : errors) {
            output << error.getLineNum() << " " << error.getErrorType() << endl;
        }
    }
    else {
        // // 语法分析输出
        // ofstream output("parser.txt");
        // ast->output(output);

        // 语义分析输出
        ofstream output("symbol.txt");
        semAnalyser.output(output);
    }

    return 0;
}
