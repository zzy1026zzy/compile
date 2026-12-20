#pragma once

#include "midend/llvm/module.hpp"
#include <unordered_set>

namespace opt {
    namespace irPass {
        // ---------- 基础清理 ----------
        // 折叠常量运算和可化简的 Phi，替换旧结果的引用。
        bool foldConstants(midend::Function& function);

        // 简化常量 br/switch，删除不可达块，修剪 Phi 的入边。
        bool simplifyCFG(midend::Function& function);

        // 从副作用指令和终结指令出发追踪依赖，删除无用定义。
        bool eliminateDeadCode(midend::Function& function);

        // ---------- 标量提升 ----------
        // Mem2Reg：按支配边界放置 Phi，沿支配树替换标量 load/store。
        void promoteAllocas(midend::Function& function);

        // ---------- 公共子表达式与循环 ----------
        // 保存通过副作用分析的函数对象。
        using PureFunctions = std::unordered_set<const midend::Value*>;

        // 反复排除有访存、副作用或调用未知目标的函数。
        PureFunctions findPureFunctions(const midend::Module& module);

        // GVN：沿支配树按操作码、类型和操作数编号复用相同表达式。
        bool eliminateCommonExpressions(midend::Function& function, const PureFunctions& pure);

        // LICM：由支配回边识别自然循环，将安全的不变量移入前置块。
        void hoistLoopInvariants(midend::Function& function);

        // ---------- 函数内联 ----------
        // 复制小型单块叶函数的指令，用实参替换形参。
        void inlineSmallFunctions(midend::Module& module);

        // ---------- 流水线辅助 ----------
        // 反复执行常量折叠、CFG 简化和死代码删除，直到稳定。
        void simplifyValues(midend::Function& function);

        // 将数字编号改成 opt.v.* 显式名称，避免删除指令后编号不连续。
        void nameResults(midend::Function& function);
    }

    // 中端总入口，按优化流水线顺序原地修改 Module。
    void optimizeIR(midend::Module& module);
}
