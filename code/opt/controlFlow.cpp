#include "controlFlow.hpp"
#include <algorithm>

namespace opt {
    vector<size_t> targetOperands(const Instruction& inst) {
        if (inst.opcode == Opcode::Br) {
            if (inst.operands.size() == 1) {
                return {0};
            }
            return {1, 2};
        }
        vector<size_t> targets;
        if (inst.opcode == Opcode::Switch) {
            for (size_t i = 1; i < inst.operands.size(); i += 2) {
                targets.push_back(i);
            }
        }
        return targets;
    }

    ControlFlow::ControlFlow(const Function& function) : blocks(function.basicBlocks) {
        int count = static_cast<int>(blocks.size());
        successors.resize(count);
        predecessors.resize(count);
        for (int i = 0; i < count; ++i) {
            indices.emplace(blocks[i].get(), i);
        }

        // 遍历每个基本块，根据终结指令建立控制流边
        for (int i = 0; i < count; ++i) {
            if (blocks[i]->instructions.empty()) {
                continue;
            }
            const auto& terminator = *blocks[i]->instructions.back();

            for (size_t slot : targetOperands(terminator)) {
                auto block = static_cast<const BasicBlock*>(terminator.operands[slot].get());
                int target = indices.at(block);
                auto& outgoing = successors[i];
                if (find(outgoing.begin(), outgoing.end(), target) == outgoing.end()) {
                    outgoing.push_back(target);
                    predecessors[target].push_back(i);
                }
            }
        }
        if (count == 0) {
            return;
        }
        vector<bool> visited(count);
        auto visit = [&](auto&& visitBlock, int block) -> void {
            if (visited[block]) {
                return;
            }
            visited[block] = true;
            for (int next : successors[block]) {
                visitBlock(visitBlock, next);
            }
            order.push_back(block);
        };
        visit(visit, 0);
        reverse(order.begin(), order.end());
    }

    void ControlFlow::buildDominators() {
        size_t count = blocks.size();

        // 初始化直接支配者、支配树和支配边界
        immediateDominator.assign(count, -1);
        children.assign(count, {});
        frontier.assign(count, {});
        if (order.empty()) {
            return;
        }

        // 记录各基本块在逆后序遍历中的位置
        vector<int> rank(count);
        for (size_t i = 0; i < order.size(); ++i) {
            rank[order[i]] = static_cast<int>(i);
        }
        immediateDominator[0] = 0;

        // 1. 寻找两个块的公共支配者
        auto intersect = [&](int a, int b) {
            while (a != b) {
                if (rank[a] > rank[b]) {
                    a = immediateDominator[a];
                } 
                else {
                    b = immediateDominator[b];
                }
            }
            return a;
        };

        // 2. 遍历基本块，更新直接支配者
        bool changed;
        do {
            changed = false;
            for (size_t i = 1; i < order.size(); ++i) {
                int block = order[i];
                int parent = -1;
                for (int pred : predecessors[block]) {
                    if (immediateDominator[pred] != -1) {
                        parent = parent == -1 ? pred : intersect(parent, pred);
                    }
                }
                if (parent != immediateDominator[block]) {
                    immediateDominator[block] = parent;
                    changed = true;
                }
            }
        } while (changed);

        // 3. 构建支配树和支配边界
        for (int block : order) {
            if (block != 0) {
                children[immediateDominator[block]].push_back(block);
            }
            if (predecessors[block].size() < 2) {
                continue;
            }
            for (int pred : predecessors[block]) {
                for (int runner = pred; runner != -1 && runner != immediateDominator[block];
                     runner = immediateDominator[runner]) {
                    auto& blocksAtFrontier = frontier[runner];
                    if (find(blocksAtFrontier.begin(), blocksAtFrontier.end(), block) == blocksAtFrontier.end()) {
                        blocksAtFrontier.push_back(block);
                    }
                    if (runner == 0) {
                        break;
                    }
                }
            }
        }
    }

    bool ControlFlow::dominates(int a, int b) const {
        while (b != -1 && a != b) {
            if (b == 0) {
                return false;
            }
            b = immediateDominator[b];
        }
        return a == b;
    }
}
