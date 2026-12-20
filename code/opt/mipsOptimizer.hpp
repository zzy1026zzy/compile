#pragma once

#include "backend/ir/mipsModule.hpp"
#include "midend/llvm/instruction.hpp"

namespace opt {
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

    // 输入已装入 lhs，结果写入 $t2。仅使用 $t0-$t2 作为临时寄存器。
    std::vector<std::string> lowerConstantArithmetic(const midend::Instruction& inst,
                                                     const std::string& lhs);
    void optimizeMips(backend::MipsModule& module);
}
