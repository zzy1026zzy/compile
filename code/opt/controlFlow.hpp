#pragma once

#include "midend/llvm/instruction.hpp"
#include <unordered_map>

namespace opt {
    using namespace midend;

    class ControlFlow {
    public:
        explicit ControlFlow(const Function& function);
        void buildDominators();

        // 判断是否存在支配关系，构成回边
        bool dominates(int a, int b) const;

        vector<BlockPtr> blocks;
        unordered_map<const BasicBlock*, int> indices;
        vector<vector<int>> successors;
        vector<vector<int>> predecessors;
        vector<int> order; // 可达块的逆后序
        vector<int> immediateDominator;
        vector<vector<int>> children;
        vector<vector<int>> frontier;
    };

    // 只返回终结指令中作为跳转目标的操作数位置。
    vector<size_t> targetOperands(const Instruction& inst);
}
