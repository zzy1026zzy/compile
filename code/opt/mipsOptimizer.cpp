#include "mipsOptimizer.hpp"
#include "controlFlow.hpp"
#include <algorithm>
#include <cstdint>
#include <unordered_map>

namespace opt {
    using namespace midend;

    namespace {
        bool isPowerOfTwo(unsigned value) {
            return value && (value & (value - 1)) == 0;
        }

        int logTwo(unsigned value) {
            int shift = 0;
            while (value > 1) {
                value >>= 1;
                ++shift;
            }
            return shift;
        }

        // 对正除数求有符号乘法逆元。q1 是误差上界，q2 决定乘数。
        pair<int64_t, int> signedMagic(unsigned divisor) {
            const uint64_t half = uint64_t{1} << 31;
            const uint64_t limit = half - 1 - half % divisor;
            uint64_t q1 = half / limit, r1 = half % limit;
            uint64_t q2 = half / divisor, r2 = half % divisor;
            int power = 31;
            do {
                ++power;
                q1 *= 2;
                r1 *= 2;
                if (r1 >= limit) {
                    ++q1;
                    r1 -= limit;
                }
                q2 *= 2;
                r2 *= 2;
                if (r2 >= divisor) {
                    ++q2;
                    r2 -= divisor;
                }
            } while (q1 < divisor - r2 || (q1 == divisor - r2 && r1 == 0));

            int64_t multiplier = static_cast<int64_t>(q2 + 1);
            if (multiplier > INT32_MAX) {
                multiplier -= int64_t{1} << 32;
            }
            return {multiplier, power - 32};
        }
    }

    vector<BlockPtr> layoutLoopBlocks(const Function& function) {
        ControlFlow flow(function);
        flow.buildDominators();
        auto blocks = function.basicBlocks;

        // 仅调整连续排列的简单循环：循环头、循环体、回边块、出口。
        for (int header = static_cast<int>(blocks.size()) - 1; header > 0; --header) {
            if (flow.predecessors[header].size() != 2 ||
                blocks[header]->instructions.empty()) {
                continue;
            }
            const auto& branch = *blocks[header]->instructions.back();
            if (branch.opcode != Opcode::Br || branch.operands.size() != 3) {
                continue;
            }

            int body = flow.indices.at(static_cast<const BasicBlock*>(branch.operands[1].get()));
            int exit = flow.indices.at(static_cast<const BasicBlock*>(branch.operands[2].get()));
            int tail = exit - 1;
            if (body != header + 1 || tail < body || !flow.dominates(header, tail) ||
                flow.successors[tail].size() != 1 || flow.successors[tail].front() != header) {
                continue;
            }

            // 只改汇编输出顺序。首次进入仍跳到循环头，回边完成 Phi 复制后自然落入循环头。
            rotate(blocks.begin() + header, blocks.begin() + body, blocks.begin() + exit);
        }
        return blocks;
    }

    vector<PhiMove> schedulePhiCopies(vector<PhiCopy> copies) {
        vector<PhiMove> moves;
        unordered_map<string, size_t> readers;
        for (const auto& copy : copies) {
            if (!copy.sourceLocation.empty()) {
                ++readers[copy.sourceLocation];
            }
        }
        while (!copies.empty()) {
            size_t ready = 0;
            for (; ready < copies.size(); ++ready) {
                // 只有目标位置的旧值不再被其他复制使用，才能安全写入
                if (readers[copies[ready].destinationLocation] == 0) {
                    break;
                }
            }

            if (ready == copies.size()) {
                // 先取出即将被覆盖的旧值，再把依赖它的复制改为读取暂存值。
                const auto& saved = copies.front();
                moves.push_back({nullptr, saved.destination});
                for (auto& copy : copies) {
                    if (copy.sourceLocation == saved.destinationLocation) {
                        copy.source = nullptr;
                        copy.sourceLocation.clear();
                    }
                }
                readers[saved.destinationLocation] = 0;
                continue;
            }
            const auto& copy = copies[ready];
            moves.push_back({copy.destination, copy.source});
            if (!copy.sourceLocation.empty()) {
                --readers[copy.sourceLocation];
            }
            copies.erase(copies.begin() + ready);
        }
        return moves;
    }

    vector<string> lowerConstantArithmetic(const Instruction& inst, const string& lhs,
                                           const string& destination) {
        auto rhs = dynamic_cast<const ConstantInt*>(inst.operands[1].get());
        if (!rhs) {
            return {};
        }
        int value = rhs->value;
        bool sign = inst.opcode == Opcode::Sdiv || inst.opcode == Opcode::Srem;
        bool remainder = inst.opcode == Opcode::Srem || inst.opcode == Opcode::Urem;
        bool divide = sign || inst.opcode == Opcode::Udiv || inst.opcode == Opcode::Urem;
        vector<string> lines;

        // 优化：如果右操作数是常量，尝试使用更高效的指令序列。
        if ((inst.opcode == Opcode::Add || inst.opcode == Opcode::Sub) &&
            value >= -32767 && value <= 32767) {
            int immediate = inst.opcode == Opcode::Add ? value : -value;
            return {"addiu " + destination + ", " + lhs + ", " + to_string(immediate)};
        }

        // 优化：如果是乘法或除法，且右操作数是 2 的幂次方，可以使用移位指令。
        if (inst.opcode == Opcode::Mul && value > 0 && isPowerOfTwo(value)) {
            return {"sll " + destination + ", " + lhs + ", " + to_string(logTwo(value))};
        }
        if (!divide || value <= 1) {
            return {};
        }

        if (isPowerOfTwo(value)) {
            int shift = logTwo(value);
            if (sign) {
                // 负数先加 2^k-1 的偏置，再右移，保证向零截断。
                if (shift == 1) {
                    lines.push_back("srl $t1, " + lhs + ", 31");
                } else {
                    lines.push_back("sra $t1, " + lhs + ", 31");
                    lines.push_back("srl $t1, $t1, " + to_string(32 - shift));
                }
                lines.push_back("addu $t2, " + lhs + ", $t1");
                if (remainder && value - 1 <= 65535) {
                    lines.push_back("andi $t2, $t2, " + to_string(value - 1));
                    lines.push_back("subu $t2, $t2, $t1");
                    return lines;
                }
                lines.push_back("sra $t2, $t2, " + to_string(shift));
            } else if (remainder && value - 1 <= 65535) {
                return {"andi $t2, " + lhs + ", " + to_string(value - 1)};
            } else {
                lines.push_back("srl $t2, " + lhs + ", " + to_string(shift));
            }
            if (remainder) {
                lines.push_back("sll $t2, $t2, " + to_string(shift));
                lines.push_back("subu $t2, " + lhs + ", $t2");
            }
            return lines;
        }
        if (!sign || inst.type.kind != Kind::Integer) {
            return {};
        }

        auto [multiplier, shift] = signedMagic(static_cast<unsigned>(value));
        lines.push_back("li $t1, " + to_string(multiplier));
        lines.push_back("mult " + lhs + ", $t1");
        lines.push_back("mfhi $t2");
        if (multiplier < 0) {
            lines.push_back("addu $t2, $t2, " + lhs);
        }
        if (shift != 0) {
            lines.push_back("sra $t2, $t2, " + to_string(shift));
        }
        lines.push_back("srl $t1, $t2, 31");
        lines.push_back("addu $t2, $t2, $t1");
        if (remainder) {
            lines.push_back("li $t1, " + to_string(value));
            lines.push_back("mul $t2, $t2, $t1");
            lines.push_back("subu $t2, " + lhs + ", $t2");
        }
        return lines;
    }

    void optimizeMips(backend::MipsModule& module) {
        auto& lines = module.textLines;
        vector<string> simplified;
        for (size_t i = 0; i < lines.size(); ++i) {
            // 立即落到目标标签时，可一起去掉跳转和它的空延迟槽。
            if (i + 2 < lines.size() && lines[i].rfind("j ", 0) == 0 && lines[i + 1] == "nop"
                && lines[i + 2] == lines[i].substr(2) + ":") {
                ++i;
                continue;
            }
            simplified.push_back(move(lines[i]));
        }
        lines.swap(simplified);
    }
}
