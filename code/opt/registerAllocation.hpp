#pragma once

#include "controlFlow.hpp"
#include <array>
#include <unordered_set>
#include <utility>

namespace opt {
    // 值对应的位置由寄存器编号或栈槽表示，负编号表示使用栈槽。
    class RegisterAllocation {
    public:
        static constexpr int temporaryCount = 7;
        static constexpr int registerCount = 15;

        explicit RegisterAllocation(const Function& function);
        int getRegister(const Value& value) const;
        bool usesBranchComparison(const Instruction& inst) const;
        vector<int> savedRegisters() const;

    private:
        unordered_map<const Value*, int> registers;
        unordered_set<const Instruction*> branchComparisons;
    };

    bool isSystemCall(const string& name);
    const string& registerName(int index);
}
