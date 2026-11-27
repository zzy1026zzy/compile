#include "codeGen.hpp"

namespace backend {

    void CodeGenerator::generate(const Module& llvmModule){
        for (const auto& global : llvmModule.globalVariables) {
            mipsGlobal(*global);
        }

        // 函数：先生成main函数，再生成其他函数
        for (const auto& function : llvmModule.functions) {
            if (function->name == "main") {
                mipsFunction(*function);
            }
        }

        for (const auto& function : llvmModule.functions) {
            if (function->name != "main") {
                mipsFunction(*function);
            }
        }
    }

    const MipsModule& CodeGenerator::getModule() const {
        return mipsModule;
    }

    // 模块遍历：全局对象进 .data
    void CodeGenerator::mipsGlobal(const GlobalVariable& global) {
        // 数组情况，遍历arraySize，输出每个元素的初始化值
        if (global.type.kind == Kind::IntArray || global.type.kind == Kind::CharArray) {
            bool isIntArray = (global.type.kind == Kind::IntArray);
            if (isIntArray) {
                appendData(".align 2");
            }
            string line = global.name + (isIntArray ? ": .word " : ": .byte ");
            for (int i = 0; i < global.type.arraySize; ++i) {
                int initValue = 0;
                if (static_cast<size_t>(i) < global.initValues.size()) {
                    const auto& constant = static_cast<const ConstantInt&>(*global.initValues[i]);
                    initValue = constant.value;
                }
                if (i > 0) {
                    line += ", ";
                }
                line += to_string(initValue);
            }
            appendData(line);
            return;
        }
        // 全局 char 输出 .byte
        if (global.type.kind == Kind::Char) {
            string line = global.name + ": .byte " + to_string(global.initValue);
            appendData(line);
        } 
        // 全局 int 输出 .align 2，再输出.word
        else {
            appendData(".align 2");
            string line = global.name + ": .word " + to_string(global.initValue);
            appendData(line);
        }
    }

    void CodeGenerator::mipsFunction(const Function& function) {
        FrameLayout frame(function);
        bool isMain = (function.name == "main");

        // 函数：frameSize()计算栈帧大小, 在函数入口处一次性调整栈指针
        appendText(function.name + ":");
        if(frame.frameSize() > 0) {
            appendText
            ("    addi $sp, $sp, -" + to_string(frame.frameSize()));
        }

        // 函数：$ra保存返回地址
        if(!isMain) {
            appendText
            ("    sw $ra, " + to_string(frame.getRaOffset()) + "($sp)");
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
                // $v0中保存返回值,$ra恢复返回地址
                if(!isMain) {
                    if(!inst.operands.empty()) {
                        loadValue(*inst.operands[0], "$v0", frame);
                    }
                    appendText("    lw $ra, " + to_string(frame.getRaOffset()) + "($sp)");
                }
                // $sp恢复栈指针
                if (frame.frameSize() > 0) {
                    appendText("    addi $sp, $sp, " + to_string(frame.frameSize()));
                }
                // 函数返回：main函数退出程序，其他函数返回调用点
                if (isMain) {
                    appendText("    li $v0, 10");
                    appendText("    syscall");
                } 
                else {
                    appendText("    jr $ra");
                    appendText("    nop");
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
            case Opcode::Udiv:
            case Opcode::Urem:
                mipsCompute(inst, frame);
                break;

            case Opcode::Call:
                mipsCall(inst, frame);
                break;

            case Opcode::Zext:
            case Opcode::Trunc:
                mipsCast(inst, frame);
                break;

            case Opcode::Gep:
                mipsGep(inst, frame);
                break;
        }
    }

    void CodeGenerator::loadValue(const Value& value, const string& reg,
                              const FrameLayout& frame) {
        // 1. 整数常量：直接用 li 把数字放进寄存器
        const ConstantInt* constant = dynamic_cast<const ConstantInt*>(&value);
        if (constant != nullptr) {
            appendText("li " + reg + ", " + to_string(constant->value));
            return;
        }

        // 2. 函数形参：从调用前预留的参数区读取形参
        const Argument* arg = dynamic_cast<const Argument*>(&value);
        if (arg != nullptr) {
            int offset = frame.frameSize() + 4 * arg->index; // 参数区在栈帧的索引
            appendText("lw " + reg + ", " + to_string(offset) + "($sp)");
            return;
        }

        // 3. 指令结果：从当前函数的结果槽读取
        const Instruction& def = dynamic_cast<const Instruction&>(value);
        int offset = frame.getResOffset(def);
        appendText("lw " + reg + ", " + to_string(offset) + "($sp)");
    }

    void CodeGenerator::loadAddress(const Value& address, const string& reg,
                                const FrameLayout& frame) {
        // 1. 全局对象：用 la 从标签拿地址。
        if (address.ref().front() == '@') {
            appendText("la " + reg + ", " + address.name);
            return;
        }

        // 2. 数组形参：从参数槽取出调用者传来的首地址。
        const Argument* arg = dynamic_cast<const Argument*>(&address);
        if (arg != nullptr) {
            loadValue(address, reg, frame);
            return;
        }

        // 3. Alloca：用 $sp 加对象偏移，得到局部对象的地址。
        const Instruction& inst = static_cast<const Instruction&>(address);
        if (inst.opcode == Opcode::Alloca) {
            int offset = frame.getObjOffset(inst);
            appendText("addiu " + reg + ", $sp, " + to_string(offset));
            return;
        }

        // 4. Gep：从临时结果槽取回已经算好的元素地址。
        loadValue(address, reg, frame);
    }

    void CodeGenerator::mipsLoad(const Instruction& inst, const FrameLayout& frame) {
        // load: [地址, 目标寄存器]。
        loadAddress(*inst.operands[0], "$t1", frame);

        if(inst.type.kind == Kind::Char) {
            appendText("lbu $t0, 0($t1)");
        } 
        else {
            appendText("lw $t0, 0($t1)");
        }

        // 将load的结果存储在栈上
        int offset = frame.getResOffset(inst);
        appendText("sw $t0, " + to_string(offset) + "($sp)");
    }

    void CodeGenerator::mipsStore(const Instruction& inst, const FrameLayout& frame) {
        // Store: [值, 地址]。
        loadValue(*inst.operands[0], "$t0", frame);
        loadAddress(*inst.operands[1], "$t1", frame);

        if(inst.type.kind == Kind::Char) {
            appendText("sb $t0, 0($t1)");
        } 
        else {
            appendText("sw $t0, 0($t1)");
        }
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
            case Opcode::Udiv:
                appendText("divu $t0, $t1");
                appendText("mflo $t2");
                break;
            case Opcode::Urem:
                appendText("divu $t0, $t1");
                appendText("mfhi $t2");
                break;
        }

        // 计算结果是char类型，截断为8位
        if(inst.type.kind == Kind::Char) {
            appendText("andi $t2, $t2, 0xFF");
        }
        storeResult(inst, "$t2", frame);
    }

    void CodeGenerator::mipsCall(const Instruction& inst, const FrameLayout& frame) {
        // 调用指令: [函数名, 参数1, 参数2, ...]。
        const auto& funcName = inst.operands[0]->name;

        // 支持io
        if (funcName == "get_int") {
            appendText("li $v0, 5");
            appendText("syscall");
            storeResult(inst, "$v0", frame);
            return;
        }

        if (funcName == "put_int") {
            loadValue(*inst.operands[1], "$a0", frame);
            appendText("li $v0, 1");
            appendText("syscall");
            return;
        }

        if (funcName == "get_char") {
            appendText("li $v0, 12");
            appendText("syscall");
            appendText("andi $v0, $v0, 0xFF"); // 截断为8位
            storeResult(inst, "$v0", frame);
            return;
        }

        if (funcName == "put_char") {
            loadValue(*inst.operands[1], "$a0", frame);
            appendText("li $v0, 11");
            appendText("syscall");
            return;
        }

        if (funcName == "get_string") {
            loadValue(*inst.operands[1], "$a0", frame);
            loadValue(*inst.operands[2], "$a1", frame);
            appendText("li $v0, 8");
            appendText("syscall");
            return;
        }

        if (funcName == "put_string") {
            loadValue(*inst.operands[1], "$a0", frame);
            appendText("li $v0, 4");
            appendText("syscall");
            return;
        }

        // 函数调用入口：传递参数
        for(int i = 1; i < inst.operands.size(); ++i) {
            loadValue(*inst.operands[i], "$t0", frame);
            appendText("sw $t0, " + to_string(4 * (i - 1)) + "($sp)");
        }
        appendText("jal " + funcName);
        appendText("nop"); 

        // 函数调用返回：将返回值 $v0 存储在栈上
        if (inst.type.kind != Kind::Void) {
            storeResult(inst, "$v0", frame);
        }
    }

    void CodeGenerator::mipsCast(const Instruction& inst, const FrameLayout& frame) {
        // 扩展或截断指令: [操作数]
        loadValue(*inst.operands[0], "$t0", frame);

        int mask = 255; // 0xFF
        if (inst.opcode == Opcode::Zext && inst.operands[0]->type.kind == Kind::Bool) {
            mask = 1; // 0x01
        } 
        appendText("andi $t1, $t0, " + to_string(mask));
        storeResult(inst, "$t1", frame);
    }

    void CodeGenerator::mipsGep(const Instruction& inst, const FrameLayout& frame) {
        // 定长数组：[基址, 0, 下标]；数组形参：[基址, 下标]。
        const Value& base = *inst.operands[0];
        const Value& index = *inst.operands.back();

        loadAddress(base, "$t0", frame);
        loadValue(index, "$t1", frame);

        // 计算数组元素的字节偏移量
        if (inst.type.kind == Kind::IntPtr) {
            appendText("sll $t1, $t1, 2"); // int类型每个元素占4字节
        }
        appendText("addu $t2, $t0, $t1");
        storeResult(inst, "$t2", frame);
    }
    
}
