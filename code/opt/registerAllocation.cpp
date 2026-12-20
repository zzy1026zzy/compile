#include "registerAllocation.hpp"
#include <algorithm>
#include <numeric>
#include <set>
#include <tuple>

namespace opt {
    bool isSystemCall(const string& name) {
        return name == "get_int" || name == "get_char" || name == "get_string" ||
               name == "put_int" || name == "put_char" || name == "put_string";
    }

    const string& registerName(int index) {
        static const array<string, RegisterAllocation::registerCount> names = {
            "$t3", "$t4", "$t5", "$t6", "$t7", "$t8", "$t9",
            "$s0", "$s1", "$s2", "$s3", "$s4", "$s5", "$s6", "$s7"
        };
        return names.at(index);
    }

    RegisterAllocation::RegisterAllocation(const Function& function) {
        ControlFlow flow(function);
        unordered_map<const Value*, size_t> useCounts;

        for (int block : flow.order) {
            for (const auto& inst : flow.blocks[block]->instructions) {
                for (const auto& operand : inst->operands) {
                    ++useCounts[operand.get()];
                }
            }
        }

        // 识别可以直接合并成 beq/bne 的比较指令
        for (int block : flow.order) {
            const auto& instructions = flow.blocks[block]->instructions;
            if (instructions.size() < 2) {
                continue;
            }
            const auto& branch = *instructions.back();
            const auto& compare = *instructions[instructions.size() - 2];
            if (branch.opcode == Opcode::Br && branch.operands.size() == 3 &&
                branch.operands[0].get() == &compare && compare.opcode == Opcode::Icmp &&
                (compare.cond == "eq" || compare.cond == "ne") && useCounts[&compare] == 1) {
                branchComparisons.insert(&compare);
            }
        }
        
        unordered_map<const Value*, int> indices;
        vector<const Value*> values;

        // 遍历所有可达基本块，收集需要分配寄存器的指令结果。
        for (int block : flow.order) {
            for (const auto& inst : flow.blocks[block]->instructions) {
                if (usesBranchComparison(*inst)) {
                    continue;
                }
                switch (inst->opcode) {
                    case Opcode::Alloca: case Opcode::Store: case Opcode::Ret:
                    case Opcode::Br: case Opcode::Switch:
                        break;

                    // 有计算结果的指令加入寄存器分配候选集合。
                    default:
                        if (inst->type.kind != Kind::Void) {
                            indices.emplace(inst.get(), static_cast<int>(values.size()));
                            values.push_back(inst.get());
                        }
                }
            }
        }

        // 统计每个基本块的 uses 和 defs
        using LiveSet = unordered_set<int>;
        size_t blocks = flow.blocks.size();

        vector<LiveSet> uses(blocks), defs(blocks), liveIn(blocks), liveOut(blocks);
        vector<unordered_map<int, LiveSet>> phiUses(blocks);
        vector<int> weight(values.size());

        for (int block : flow.order) {
            for (const auto& inst : flow.blocks[block]->instructions) {
                if (inst->opcode == Opcode::Phi) {
                    // Phi 的操作数在各自的前驱边上使用
                    for (size_t i = 0; i < inst->operands.size(); i += 2) {
                        auto value = indices.find(inst->operands[i].get());
                        if (value != indices.end()) {
                            // 获取当前输入值对应的前驱基本块
                            auto pred = static_cast<const BasicBlock*>(inst->operands[i + 1].get());
                            // 记录从 pred 跳转到 block 时需要保留的值
                            phiUses[flow.indices.at(pred)][block].insert(value->second);
                            ++weight[value->second];
                        }
                    }
                } 
                else {
                    // 普通指令的操作数，如果尚未在本块定义，就记录到 uses
                    for (const auto& operand : inst->operands) {
                        auto value = indices.find(operand.get());
                        if (value == indices.end()) {
                            continue;
                        }
                        ++weight[value->second];
                        if (!defs[block].count(value->second)) {
                            uses[block].insert(value->second);
                        }
                    }
                }
                // 将当前指令产生的结果加入本块的 defs
                auto result = indices.find(inst.get());
                if (result != indices.end()) {
                    defs[block].insert(result->second);
                }
            }
        }

        // 根据理论课学习的数据流分析计算 liveIn/liveOut
        bool changed;
        do {
            changed = false;

            // 按逆序遍历基本块，使后继块的信息向前驱传播
            for (auto it = flow.order.rbegin(); it != flow.order.rend(); ++it) {
                int block = *it;

                // OUT[B]：所有后继的入口活跃值，以及对应边上的 Phi 输入
                LiveSet out;
                for (int next : flow.successors[block]) {
                    out.insert(liveIn[next].begin(), liveIn[next].end());
                    auto edge = phiUses[block].find(next);
                    if (edge != phiUses[block].end()) {
                        out.insert(edge->second.begin(), edge->second.end());
                    }
                }

                // IN[B] = USE[B] ∪ (OUT[B] - DEF[B])
                LiveSet in = uses[block];
                for (int value : out) {
                    if (!defs[block].count(value)) {
                        in.insert(value);
                    }
                }

                // 记录本轮变化，并更新当前基本块的活跃集合
                changed |= in != liveIn[block] || out != liveOut[block];
                liveIn[block].swap(in);
                liveOut[block].swap(out);
            }
        } while (changed);

        // interference ：干涉图的邻接表
        vector<LiveSet> interference(values.size());
        vector<bool> acrossCall(values.size());
        auto addInterference = [&](int definition, const LiveSet& live) {
            for (int other : live) {
                if (definition != other) {
                    interference[definition].insert(other);
                    interference[other].insert(definition);
                }
            }
        };

        // 逐个基本块处理，从块出口的活跃集合开始向前追踪
        for (int block : flow.order) {
            LiveSet live = liveOut[block];
            const auto& instructions = flow.blocks[block]->instructions;

            // 从最后一条指令向第一条指令扫描，逐步恢复每个位置的活跃集合
            for (auto it = instructions.rbegin(); it != instructions.rend(); ++it) {
                const auto& inst = *it;
                auto definition = indices.find(inst.get());

                // 当前指令产生新值，与仍活跃的其他值建立干涉
                if (definition != indices.end()) {
                    addInterference(definition->second, live);
                    live.erase(definition->second);
                }

                // 对普通函数调用，记录调用结束后仍需要保留的旧值
                if (inst->opcode == Opcode::Call && !isSystemCall(inst->operands[0]->name)) {
                    for (int value : live) {
                        acrossCall[value] = true;
                    }
                }

                // 普通指令的操作数在执行前必须存在，加入活跃集合
                if (inst->opcode != Opcode::Phi) {
                    for (const auto& operand : inst->operands) {
                        auto use = indices.find(operand.get());
                        if (use != indices.end()) {
                            live.insert(use->second);
                        }
                    }
                }
            }
        }

        // 图着色：先给跨调用和使用频繁的值着色，冲突时由 FrameLayout 只分配一个溢出槽。
        vector<int> order(values.size());
        iota(order.begin(), order.end(), 0);

        // 按跨调用、使用次数和干涉度从高到低排序。
        stable_sort(order.begin(), order.end(), [&](int a, int b) {
            return make_tuple(bool(acrossCall[a]), weight[a], interference[a].size()) >
                   make_tuple(bool(acrossCall[b]), weight[b], interference[b].size());
        });

        vector<int> colors(values.size(), -1);

        // 按优先级依次给每个候选值着色
        for (int value : order) {

            // 遍历当前值的所有干涉邻居，标记已经被占用的颜色
            array<bool, registerCount> used{};
            for (int other : interference[value]) {
                if (colors[other] >= 0) {
                    used[colors[other]] = true;
                }
            }

            // 跨调用的值从 $s0 开始选择，其他值从 $t3 开始选择
            int first = acrossCall[value] ? temporaryCount : 0;

            // 寻找第一个没有被干涉邻居占用的物理寄存器
            for (int color = first; color < registerCount; ++color) {
                if (!used[color]) {
                    colors[value] = color;
                    registers.emplace(values[value], color);
                    break;
                }
            }
        }
    }

    int RegisterAllocation::getRegister(const Value& value) const {
        auto found = registers.find(&value);
        return found == registers.end() ? -1 : found->second;
    }

    bool RegisterAllocation::usesBranchComparison(const Instruction& inst) const {
        return branchComparisons.count(&inst) != 0;
    }

    vector<int> RegisterAllocation::savedRegisters() const {
        set<int> saved;
        for (const auto& entry : registers) {
            if (entry.second >= temporaryCount) {
                saved.insert(entry.second);
            }
        }
        return vector<int>(saved.begin(), saved.end());
    }
}
