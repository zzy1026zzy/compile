#pragma once
#include "backend/ir/mipsModule.hpp"
#include "midend/llvm/module.hpp"
#include <unordered_map>

using namespace std;
using namespace midend;

namespace backend {

    class FrameLayout {
    public:
        explicit FrameLayout(const Function& function) {
            // 计算函数需要的最大栈空间
            int maxArg = 0;
            for (const auto& block : function.basicBlocks) {
                for (const auto& inst : block->instructions) {
                    if (inst->opcode == Opcode::Call) {
                        int argCount = inst->operands.size() - 1; // 函数名不算参数
                        maxArg = max(maxArg, argCount);
                    }
                }
            }
            int nextOffset = maxArg * 4; // 参数占用的栈空间，按4字节对齐
            

            // 遍历函数的基本块和指令，计算每个alloca指令和有返回值的指令的栈偏移
            for (const auto& block : function.basicBlocks) {
                for (const auto& inst : block->instructions) {
                    switch (inst->opcode) {
                        // 分配栈空间, 初版只支持 int
                        case Opcode::Alloca: 
                            objOffsets.emplace(inst.get(), nextOffset);
                            nextOffset += 4;
                            break;
                        
                        // 没有返回值，不需要分配栈空间
                        case Opcode::Store:
                        case Opcode::Ret:
                        case Opcode::Br:
                        case Opcode::Switch:
                            break;

                        // 有返回值的指令，需要分配栈空间
                        default:
                            if(inst->type.kind != Kind::Void) {
                                resOffsets.emplace(inst.get(), nextOffset);
                                nextOffset += 4;
                            }
                    }
                }
            }
            // 计算总的栈帧大小，8字节对齐
            if (function.name != "main") {
                raOffset = nextOffset;
                nextOffset += 4;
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

    private:
        unordered_map<const Instruction*, int> objOffsets;
        unordered_map<const Instruction*, int> resOffsets;
        int size = 0;
        int raOffset = 0; // 保存返回地址的偏移量
    };
}