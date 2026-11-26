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
            // 相对于函数建帧后的 $sp
            int nextOffset = 0;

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

    private:
        unordered_map<const Instruction*, int> objOffsets;
        unordered_map<const Instruction*, int> resOffsets;
        int size = 0;
    };
}