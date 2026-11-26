#include <iostream>
#include <fstream>
#include <string>
#include <algorithm>
#include "frontend/parser.hpp"
#include "midend/smeAnalyzer.hpp"
#include "midend/irBuilder.hpp"
#include "backend/codeGen/codeGen.hpp"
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

    // 构建lexer，完成词法分析
    Lexer lexer(source);
    lexer.scan_all();

    // 构建parser，完成语法分析
    vector<Token> tokenList = lexer.get_tokenList();
    Parser parser(tokenList);
    Nodeptr ast = parser.parseCompUnit();
    
    // 调用semAnalyser，完成语义分析
    shared_ptr<midend::SymbolList> symbolList = nullptr;
    midend::SemAnalyser semAnalyser(symbolList);
    semAnalyser.analyze(*ast);

    // 选择错误输出 or 正确输出
    if(Errors.hasErrors()) {
        // 错误输出
        ofstream output("error.txt");
        auto errors = Errors.getErrors();

        // fix: 添加按行号稳定排序
        stable_sort(errors.begin(), errors.end(), [](const Error& left, const Error& right) {
            return left.getLineNum() < right.getLineNum();
        });
        
        for (const auto& error : errors) {
            output << error.getLineNum() << " " << error.getErrorType() << endl;
        }
        return 0;
    }
    else {
        // 词法分析输出
        ofstream lexerOutput("lexer.txt");
        for (const auto& token : tokenList) {
            if (token.getType() != TokenType::EOFTK) {
                lexerOutput << token.getType() << " " << token.getWord() << endl;
            }
        }

        // 语法分析输出
        ofstream parserOutput("parser.txt");
        ast->output(parserOutput);

        // 语义分析输出
        ofstream symbolOutput("symbol.txt");
        semAnalyser.output(symbolOutput);
    }

    // 调用IRBuilder，完成LLVM IR生成
    midend::IRBuilder builder(semAnalyser.getAllScopes());
    builder.build(*ast);

    std::ofstream irOutput("llvm_ir.txt");
    irOutput << builder.getModule().toString();

    // 调用CodeGenerator，完成MIPS代码生成
    backend::CodeGenerator codeGen;
    codeGen.generate(builder.getModule());

    std::ofstream mipsOutput("mips.txt");
    mipsOutput << codeGen.getModule().toString();
    
    return 0;
}
