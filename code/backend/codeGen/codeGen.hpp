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

        void mipsGlobal(const GlobalVariable& global);
        void mipsFunction(const Function& function);
        void mipsInstruction(const Instruction& inst,
                             const FrameLayout& frame, bool isMain);
        void mipsCall(const Instruction& inst, const FrameLayout& frame);

    };

}