#include "codeGen.hpp"

namespace backend {

    void CodeGenerator::generate(const Module& llvmModule){
        for (const auto& global : llvmModule.globalVariables) {
            mipsGlobal(*global);
        }

        for (const auto& function : llvmModule.functions) {
            mipsFunction(*function);
        }
    }

    const MipsModule& CodeGenerator::getModule() const {
        return mipsModule;
    }

    // 模块遍历：全局对象进 .data，函数进 .text。
    void CodeGenerator::mipsGlobal(const GlobalVariable& global) {
        string line = global.name + ": .word " + to_string(global.initValue);
        mipsModule.dataLines.push_back(line);   
    }

    void CodeGenerator::mipsFunction(const Function& function) {
        FrameLayout frame(function);
        bool isMain = (function.name == "main");

        // frameSize()计算栈帧大小, 在函数入口处一次性调整栈指针
        mipsModule.textLines.push_back(function.name + ":");
        if(frame.frameSize() > 0) {
            mipsModule.textLines.push_back
            ("    addi $sp, $sp, -" + to_string(frame.frameSize()));
        }
        
        // 遍历函数的基本块和指令
        for (const auto& block : function.basicBlocks) {
            for (const auto& inst : block->instructions) {
                mipsInstruction(*inst, frame, isMain);
            }
        }
    }

    void CodeGenerator::mipsInstruction(const Instruction& inst, const FrameLayout& frame, bool isMain) {
        switch (inst.opcode) {
            case Opcode::Alloca:
                break;

            case Opcode::Ret: {
                // 在函数返回时恢复栈指针
                if (frame.frameSize() > 0) {
                    mipsModule.textLines.push_back
                    ("    addi $sp, $sp, " + to_string(frame.frameSize()));
                }
                if (isMain) {
                    mipsModule.textLines.push_back("    li $v0, 10");
                    mipsModule.textLines.push_back("    syscall");
                } 
                else {
                    mipsModule.textLines.push_back("    jr $ra");
                }
                break;
            }
        }
    }


}