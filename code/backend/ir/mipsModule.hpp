#pragma once

#include <vector>
#include <string>


using namespace std;

namespace backend {

    class MipsModule {
    public:
        vector<string> dataLines;
        vector<string> textLines;

        string toString() const {
            string result;
            result += ".data\n";
            for (const auto& line : dataLines) {
                result += line + "\n";
            }
            result += ".text\n";
            for (const auto& line : textLines) {
                result += line + "\n";
            }
            return result;
        }
    };

}