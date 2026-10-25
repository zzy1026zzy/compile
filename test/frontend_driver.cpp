#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include "frontend/parser.hpp"
#include "error.hpp"

using namespace std;
using namespace frontend;

int main() {
    ifstream input("testfile.txt");
    if (!input) {
        cerr << "read testfile.txt failed!";
        return 1;
    }
    string source(istreambuf_iterator<char>(input), istreambuf_iterator<char>{});
    try {
        Lexer lexer(source);
        lexer.scan_all();
        auto tokens = lexer.get_tokenList();
#ifndef TEST_LEXER
        Parser parser(tokens);
        Nodeptr ast = parser.parseCompUnit();
#endif
        if (Errors.hasErrors()) {
            ofstream output("error.txt");
            auto errors = Errors.getErrors();
            stable_sort(errors.begin(), errors.end(), [](const Error& left, const Error& right) {
                return left.getLineNum() < right.getLineNum();
            });
            for (const auto& error : errors) {
                output << error.getLineNum() << " " << error.getErrorType() << endl;
            }
        }
        else {
#ifdef TEST_LEXER
            ofstream output("lexer.txt");
            for (const auto& token : tokens) {
                if (token.getType() != TokenType::EOFTK) {
                    output << token.getType() << " " << token.getWord() << endl;
                }
            }
#else
            ofstream output("parser.txt");
            ast->output(output);
#endif
        }
    }
    catch (const exception& error) {
        cerr << error.what() << endl;
        return 1;
    }
    return 0;
}
