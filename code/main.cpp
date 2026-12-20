#include <iostream>
#include <fstream>
#include <string>
#include <algorithm>
#include "frontend/parser.hpp"
#include "midend/smeAnalyzer.hpp"
#include "midend/irBuilder.hpp"
#include "backend/codeGen/codeGen.hpp"
#include "opt/irOptimizer.hpp"
#include "opt/mipsOptimizer.hpp"
#include "error.hpp"

using namespace std;
using namespace frontend;

int main(int argc, char* argv[]) {
    // 竞速平台不传参数，默认输出优化后的目标代码。
    bool optimize = true;
    bool dumpOpt = false;
    for (int i = 1; i < argc; ++i) {
        string option = argv[i];
        if (option == "-O0") {
            optimize = false;
        } 
        else if (option == "-O1") {
            optimize = true;
        } 
        else if (option == "--dump-opt") {
            dumpOpt = true;
        } 
        else {
            cerr << "Usage: Compiler [-O0|-O1] [--dump-opt]\n";
            return 1;
        }
    }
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

    // 代码生成1：调用IRBuilder，完成LLVM IR生成
    midend::IRBuilder builder(semAnalyser.getAllScopes());
    builder.build(*ast);

    // 代码生成2：调用CodeGenerator，完成MIPS汇编生成
    auto& module = builder.getModule();
    string baseIR = module.toString();
    string baseMips;
    if (!optimize || dumpOpt) {
        backend::CodeGenerator codeGen;
        codeGen.generate(module);
        baseMips = codeGen.getModule().toString();
    }

    string optimizedIR;
    string optimizedMips;
    if (optimize || dumpOpt) {
        // 代码优化1：调用irOptimizer，完成LLVM IR优化
        opt::optimizeIR(module);
        optimizedIR = module.toString();
        backend::CodeGenerator codeGen(true);
        codeGen.generate(module);

        // 代码优化2：调用mipsOptimizer，完成MIPS汇编优化
        auto mipsModule = codeGen.getModule();
        opt::optimizeMips(mipsModule);
        optimizedMips = mipsModule.toString();
    }

    // 输出文件（优化版/非优化版）
    ofstream("llvm_ir.txt") << (optimize ? optimizedIR : baseIR);
    ofstream("mips.txt") << (optimize ? optimizedMips : baseMips);
    if (dumpOpt) {
        ofstream("llvm_ir_before.txt") << baseIR;
        ofstream("llvm_ir_after.txt") << optimizedIR;
        ofstream("mips_before.txt") << baseMips;
        ofstream("mips_after.txt") << optimizedMips;
    }
    
    return 0;
}
