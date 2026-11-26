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

            case Opcode::Load:
                mipsLoad(inst, frame);
                break;
            case Opcode::Store:
                mipsStore(inst, frame);
                break;

            case Opcode::Add:
            case Opcode::Sub:
            case Opcode::Mul:
            case Opcode::Sdiv:
            case Opcode::Srem:
                mipsCompute(inst, frame);
                break;

            case Opcode::Call:
                mipsCall(inst, frame);
                break;
        }
    }

    void CodeGenerator::loadValue(const Value& value, const string& reg,
                              const FrameLayout& frame) {
        // 常量整数：加载立即数，直接li
        if (const auto* constant = dynamic_cast<const ConstantInt*>(&value)) {
            appendText("li " + reg + ", " + to_string(constant->value));
            return;
        }

        // 局部变量：使用lw从栈中加载
        const auto& def = dynamic_cast<const Instruction&>(value);
        appendText("lw " + reg + ", " + to_string(frame.getResOffset(def)) + "($sp)");
    }

    void CodeGenerator::loadAddress(const Value& address, const string& reg,
                                const FrameLayout& frame) {
        // 全局地址：来自全局变量，直接la
        if (address.ref().front() == '@') {
            appendText("la " + reg + ", " + address.name);
            return;
        }

        // 局部地址：来自alloca指令，计算栈偏移
        const auto& allocaInst = static_cast<const Instruction&>(address);
        int offset = frame.getObjOffset(allocaInst);
        appendText("addiu " + reg + ", $sp, " + to_string(offset));
    }

    void CodeGenerator::mipsLoad(const Instruction& inst, const FrameLayout& frame) {
        // load: [地址, 目标寄存器]。
        loadAddress(*inst.operands[0], "$t1", frame);
        appendText("lw $t0, 0($t1)");

        // 目前分配策略是将load的结果存储在栈上
        int offset = frame.getResOffset(inst);
        appendText("sw $t0, " + to_string(offset) + "($sp)");
    }

    void CodeGenerator::mipsStore(const Instruction& inst, const FrameLayout& frame) {
        // Store: [值, 地址]。
        loadValue(*inst.operands[0], "$t0", frame);
        loadAddress(*inst.operands[1], "$t1", frame);
        appendText("sw $t0, 0($t1)");
    }

    void CodeGenerator::mipsCompute(const Instruction& inst, const FrameLayout& frame) {
        // 计算指令: [操作数1, 操作数2]。
        loadValue(*inst.operands[0], "$t0", frame);
        loadValue(*inst.operands[1], "$t1", frame);

        string op;
        switch (inst.opcode) {
            case Opcode::Add: 
                appendText("add $t2, $t0, $t1");
                break;
            case Opcode::Sub:
                appendText("sub $t2, $t0, $t1");
                break;
            case Opcode::Mul:
                appendText("mul $t2, $t0, $t1");
                break;
            case Opcode::Sdiv:
                appendText("div $t0, $t1");
                appendText("mflo $t2");
                break;
            case Opcode::Srem:
                appendText("div $t0, $t1");
                appendText("mfhi $t2");
                break;
        }
        // 将结果存储在栈上
        storeResult(inst, "$t2", frame);
    }

    void CodeGenerator::mipsCall(const Instruction& inst, const FrameLayout& frame) {
        // 调用指令: [函数名, 参数1, 参数2, ...]。
        const auto& funcName = inst.operands[0]->name;

        // 目前只支持io
        if (funcName == "get_int") {
            appendText("li $v0, 5");
            appendText("syscall");
            storeResult(inst, "$v0", frame);
        }

        if (funcName == "put_int") {
            loadValue(*inst.operands[1], "$a0", frame);
            appendText("li $v0, 1");
            appendText("syscall");
        }

        if (funcName == "put_char") {
            loadValue(*inst.operands[1], "$a0", frame);
            appendText("li $v0, 11");
            appendText("syscall");
        }
    }
    
}
