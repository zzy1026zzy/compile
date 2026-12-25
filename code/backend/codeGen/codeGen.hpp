#pragma once

#include "backend/ir/mipsModule.hpp"
#include "backend/codeGen/frameLayout.hpp"
#include "midend/llvm/module.hpp"

using namespace std;
using namespace midend;

namespace backend {

    class CodeGenerator {
    public:
        explicit CodeGenerator(bool optimize = false) : optimize(optimize) {}
        void generate(const Module& llvmModule);
        const MipsModule& getModule() const;

    private:
        MipsModule mipsModule;
        bool optimize;
        const BasicBlock* curBlock = nullptr;
        const BasicBlock* nextBlock = nullptr; // 汇编中紧邻的下一个基本块
        unsigned nextEdge = 0;
        
        void appendData(const string& line) {
            mipsModule.dataLines.push_back(line);
        }

        void appendText(const string& line) {
            mipsModule.textLines.push_back(line);
        }

        void storeResult(const Instruction& inst,const string& reg, const FrameLayout& frame) {
            // 查询这个指令结果被分配到寄存器
            int assigned = frame.getRegister(inst);
            if (assigned >= 0) {
                const auto& destination = opt::registerName(assigned);

                // 计算结果已经在目标寄存器中时，可以省略复制。
                if (destination != reg) {
                    appendText("move " + destination + ", " + reg);
                }
                return;
            }

            // 没有分配到寄存器时，将计算结果写入预留的栈槽
            int offset = frame.getResOffset(inst);
            appendText("sw " + reg + ", " + to_string(offset) + "($sp)");
        }
        string resultRegister(const Instruction& inst, const string& fallback, const FrameLayout& frame);
        string valueRegister(const Value& value, const string& scratch, const FrameLayout& frame);
        string addressRegister(const Value& value, const string& scratch, const FrameLayout& frame);


        string blockLabel(const string& functionName, const Value& block) {
            return "__label.." + functionName + "." + block.name;
        }

        void mipsGlobal(const GlobalVariable& global);
        void mipsFunction(const Function& function);
        void mipsInstruction(const Instruction& inst, const string& functionName,
                             const FrameLayout& frame, bool isMain);
        
        void loadValue(const Value& value, const string& reg,
                       const FrameLayout& frame);
        void loadAddress(const Value& address, const string& reg,
                        const FrameLayout& frame);

        void mipsStore(const Instruction& inst, const FrameLayout& frame);
        void mipsLoad(const Instruction& inst, const FrameLayout& frame);
        void mipsCompute(const Instruction& inst, const FrameLayout& frame);
        void mipsCall(const Instruction& inst, const FrameLayout& frame);
        void mipsCast(const Instruction& inst, const FrameLayout& frame);
        void mipsGep(const Instruction& inst, const FrameLayout& frame);

        // 分支跳转
        void mipsIcmp(const Instruction& inst, const FrameLayout& frame);
        void mipsBr(const Instruction& inst, const FrameLayout& frame,
                    const string& functionName);
        void mipsSwitch(const Instruction& inst, const FrameLayout& frame,
                        const string& functionName);
        void emitPhiCopies(const BasicBlock& target, const FrameLayout& frame);
        bool hasPhiCopies(const BasicBlock& target) const;
    };
}
