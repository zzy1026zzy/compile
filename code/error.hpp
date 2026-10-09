#pragma once
#include <vector>
using namespace std;

class Error {
    public:
        Error(int lineNum, char errorType) : lineNum(lineNum), errorType(errorType) {}

        int getLineNum() const {
            return lineNum;
        }

        char getErrorType() const {
            return errorType;
        }

    private:
        int lineNum;
        char errorType;
};

class ErrorCollector {
    public:
        ErrorCollector() = default;

        bool hasErrors() const {
            return !errorList.empty();
        }

        void addError(int lineNum, char errorType) {
            errorList.push_back(Error(lineNum, errorType));
        }

        vector<Error> getErrors() const {
            return errorList;
        }
    private:
        vector<Error> errorList;
};

// 全局实例
inline ErrorCollector Errors;