#pragma once
#include "backend/ir/mipsModule.hpp"
#include "midend/llvm/module.hpp"
#include "opt/registerAllocation.hpp"
#include <unordered_map>

using namespace std;
using namespace midend;

namespace backend {

    class FrameLayout {
    public:
        explicit FrameLayout(const Function& function, const opt::RegisterAllocation* allocation = nullptr)
            : allocation(allocation), saveRa(function.name != "main" && !allocation) {

            // 计算函数需要的最大栈空间
            int maxArg = 0;

            // 遍历函数内所有指令，找出一次函数调用最多需要传递多少参数
            for (const auto& block : function.basicBlocks) {
                for (const auto& inst : block->instructions) {
                    if (inst->opcode == Opcode::Call) {
                        // 优化模式下，系统调用直接使用 $a0/$a1 等寄存器传参。
                        if (allocation && opt::isSystemCall(inst->operands[0]->name)) {
                            continue;
                        }
                        
                        if (function.name != "main") {
                            saveRa = true;
                        }
                        int argCount = inst->operands.size() - 1; // 函数名不算参数
                        maxArg = max(maxArg, argCount);
                    }
                }
            }
            // 参数占用的栈空间，按4字节对齐
            int nextOffset = maxArg * 4; 

            // 遍历基本块和指令，计算alloca和有返回值的指令的栈偏移
            for (const auto& block : function.basicBlocks) {
                for (const auto& inst : block->instructions) {
                    switch (inst->opcode) {
                        case Opcode::Alloca: {
                            Kind kind = inst->type.kind;
                            bool isChar = (kind == Kind::Char || kind == Kind::CharArray);
                            bool isArray = (kind == Kind::IntArray || kind == Kind::CharArray);
                            int elementSize = isChar ? 1 : 4;
                            int count = isArray ? inst->type.arraySize : 1;

                            // 对齐到4字节边界
                            if (!isChar) {
                                nextOffset = (nextOffset + 3) / 4 * 4;
                            }
                            objOffsets.emplace(inst.get(), nextOffset);
                            nextOffset += elementSize * count;
                            break;
                        }
                        
                        // 没有返回值，不需要分配栈空间
                        case Opcode::Store:
                        case Opcode::Ret:
                        case Opcode::Br:
                        case Opcode::Switch:
                            break;

                        // 有返回值的指令
                        default:
                            // 只有在没有寄存器分配的情况下，才需要为返回值分配栈空间
                            if(inst->type.kind != Kind::Void && getRegister(*inst) < 0 &&
                                !usesBranchComparison(*inst)) {
                                nextOffset = (nextOffset + 3) / 4 * 4; // 对齐到4字节
                                resOffsets.emplace(inst.get(), nextOffset);
                                nextOffset += 4;
                            }
                    }
                }
            }

            // 如果函数中存在普通函数调用，为返回地址预留空间
            if (saveRa) {
                nextOffset = (nextOffset + 3) / 4 * 4; // 对齐到4字节
                raOffset = nextOffset;
                nextOffset += 4;
            }

            if (allocation && function.name != "main") {
                // 遍历当前函数实际使用的 $s 寄存器，为其旧值预留保存空间
                for (int reg : allocation->savedRegisters()) {
                    nextOffset = (nextOffset + 3) / 4 * 4;
                    savedRegisters.emplace_back(reg, nextOffset);
                    nextOffset += 4;
                }
            }
            size = (nextOffset + 7) / 8 * 8;
        }

        int frameSize() const {
            return size;
        }

        int getObjOffset(const Instruction& alloca) const {
            return objOffsets.at(&alloca);
        }

        int getResOffset(const Instruction& inst) const {
            return resOffsets.at(&inst);
        }

        int getRaOffset() const {
            return raOffset;
        }

        int getRegister(const Value& value) const {
            return allocation ? allocation->getRegister(value) : -1;
        }

        bool usesBranchComparison(const Instruction& inst) const {
            return allocation && allocation->usesBranchComparison(inst);
        }

        bool savesReturnAddress() const {
            return saveRa;
        }

        const vector<pair<int, int>>& getSavedRegisters() const {
            return savedRegisters;
        }

    private:
        unordered_map<const Instruction*, int> objOffsets;
        unordered_map<const Instruction*, int> resOffsets;
        int size = 0;
        int raOffset = 0; // 保存返回地址的偏移量
        const opt::RegisterAllocation* allocation;
        bool saveRa;
        vector<pair<int, int>> savedRegisters;
    };
}
