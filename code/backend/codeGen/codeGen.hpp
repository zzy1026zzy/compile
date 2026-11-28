#pragma once

#include "backend/ir/mipsModule.hpp"
#include "backend/codeGen/frameLayout.hpp"
#include "midend/llvm/module.hpp"

using namespace std;
using namespace midend;

namespace backend {

    class CodeGenerator {
    public:
        CodeGenerator() = default;
        void generate(const Module& llvmModule);
        const MipsModule& getModule() const;

    private:
        MipsModule mipsModule;
        
        void appendData(const string& line) {
            mipsModule.dataLines.push_back(line);
        }

        void appendText(const string& line) {
            mipsModule.textLines.push_back(line);
        }

        void storeResult(const Instruction& inst,const string& reg, const FrameLayout& frame) {
            int offset = frame.getResOffset(inst);
            appendText("sw " + reg + ", " + to_string(offset) + "($sp)");
        }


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
    };
}
