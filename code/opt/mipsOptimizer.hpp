#pragma once

#include "backend/ir/mipsModule.hpp"
#include "midend/llvm/instruction.hpp"

namespace opt {
    // 只调整基本块输出顺序，保留原 IR 的控制流和 Phi 入边。
    std::vector<midend::BlockPtr> layoutLoopBlocks(const midend::Function& function);

    struct PhiCopy {
        const midend::Instruction* destination;
        const midend::Value* source;
        std::string destinationLocation;
        std::string sourceLocation;
    };

    struct PhiMove {
        // destination 为空时保存 source；source 为空时读取暂存值。
        const midend::Instruction* destination;
        const midend::Value* source;
    };

    std::vector<PhiMove> schedulePhiCopies(std::vector<PhiCopy> copies);

    // 常量加减、移位直接写入目标寄存器，除法和取模仍使用 $t2 暂存。
    std::vector<std::string> lowerConstantArithmetic(const midend::Instruction& inst,
                                                     const std::string& lhs, const std::string& destination);
    void optimizeMips(backend::MipsModule& module);
}
