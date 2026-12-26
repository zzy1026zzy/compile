#include "codeGen.hpp"
#include "opt/mipsOptimizer.hpp"
#include <memory>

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
                if (i < global.initValues.size()) {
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
        unique_ptr<opt::RegisterAllocation> allocation;

        // 第一阶段：计算当前函数的寄存器分配方案
        if (optimize) {
            allocation = make_unique<opt::RegisterAllocation>(function);
        }
        // 第二阶段：计算当前函数的栈帧布局
        FrameLayout frame(function, allocation.get());
        bool isMain = (function.name == "main");

        // 函数：frameSize()计算栈帧大小, 在函数入口处一次性调整栈指针
        appendText(function.name + ":");
        if(frame.frameSize() > 0) {
            appendText
            ("    addi $sp, $sp, -" + to_string(frame.frameSize()));
        }

        // 函数：$ra保存返回地址
        if(frame.savesReturnAddress()) {
            appendText
            ("    sw $ra, " + to_string(frame.getRaOffset()) + "($sp)");
        }
        for (const auto& [reg, offset] : frame.getSavedRegisters()) {
            appendText("sw " + opt::registerName(reg) + ", " + to_string(offset) + "($sp)");
        }
        
        // 第三阶段：按汇编布局逐块生成指令，当前块仍用于匹配 Phi 前驱。
        auto blocks = optimize ? opt::layoutLoopBlocks(function) : function.basicBlocks;
        for (size_t i = 0; i < blocks.size(); ++i) {
            const auto& block = blocks[i];
            nextBlock = i + 1 < blocks.size() ? blocks[i + 1].get() : nullptr;
            curBlock = block.get();
            appendText(blockLabel(function.name, *block) + ":");
            for (const auto& inst : block->instructions) {
                mipsInstruction(*inst, function.name, frame, isMain);
            }
        }
    }

    void CodeGenerator::mipsInstruction(const Instruction& inst, const string& functionName,
        const FrameLayout& frame, bool isMain) {
        switch (inst.opcode) {
            case Opcode::Alloca:
            case Opcode::Phi:
                break;

            case Opcode::Ret: {
                // $v0中保存返回值,$ra恢复返回地址
                if(!isMain) {
                    if(!inst.operands.empty()) {
                        loadValue(*inst.operands[0], "$v0", frame);
                    }
                    if (frame.savesReturnAddress()) {
                        appendText("    lw $ra, " + to_string(frame.getRaOffset()) + "($sp)");
                    }
                    for (const auto& [reg, offset] : frame.getSavedRegisters()) {
                        appendText("lw " + opt::registerName(reg) + ", " + to_string(offset) + "($sp)");
                    }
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
            case Opcode::And:
            case Opcode::Or:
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
            case Opcode::Icmp:
                if (!frame.usesBranchComparison(inst)) {
                    mipsIcmp(inst, frame);
                }
                break;
            case Opcode::Br:
                mipsBr(inst, frame, functionName);
                break;
            case Opcode::Switch:
                mipsSwitch(inst, frame, functionName);
                break;
        }
    }

    // resultRegister：负责根据指令找到对应的物理寄存器
    string CodeGenerator::resultRegister(const Instruction& inst, const string& fallback, const FrameLayout& frame) {
        int reg = frame.getRegister(inst);
        return reg < 0 ? fallback : opt::registerName(reg);
    }

    // valueRegister：获取操作数所在的寄存器，必要时从内存加载
    string CodeGenerator::valueRegister(const Value& value, const string& scratch, const FrameLayout& frame) {
        // 查询这个 Value 是否已经分配到物理寄存器。
        int reg = frame.getRegister(value);
        if (reg >= 0) {
            return opt::registerName(reg);
        }

        // 常量 0 直接用 $zero 寄存器。
        if (optimize) {
            auto constant = dynamic_cast<const ConstantInt*>(&value);
            if (constant && constant->value == 0) {
                return "$zero";
            }
        }

        // 没有分配寄存器时，将值加载到指定的临时寄存器中
        loadValue(value, scratch, frame);
        return scratch;
    }

    // addressRegister：负责根据 Value 找到对应的地址寄存器
    string CodeGenerator::addressRegister(const Value& value, const string& scratch, const FrameLayout& frame) {
        int reg = frame.getRegister(value);
        if (reg >= 0) {
            return opt::registerName(reg);
        }
        loadAddress(value, scratch, frame);
        return scratch;
    }

    void CodeGenerator::loadValue(const Value& value, const string& reg,
                              const FrameLayout& frame) {
        // 优化：值已经在某个物理寄存器中。
        int assigned = frame.getRegister(value);
        if (assigned >= 0) {
            const auto& source = opt::registerName(assigned);
            if (source != reg) {
                appendText("move " + reg + ", " + source);
            }
            return;
        }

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
        auto destination = resultRegister(inst, "$t0", frame);
        string operation = inst.type.kind == Kind::Char ? "lbu " : "lw ";
        if (optimize) {
            auto address = dynamic_cast<const Instruction*>(inst.operands[0].get());
            if (address && address->opcode == Opcode::Alloca) {
                appendText(operation + destination + ", " + to_string(frame.getObjOffset(*address)) + "($sp)");
                storeResult(inst, destination, frame);
                return;
            }
        }
        auto address = addressRegister(*inst.operands[0], "$t1", frame);
        appendText(operation + destination + ", 0(" + address + ")");
        storeResult(inst, destination, frame);
    }

    void CodeGenerator::mipsStore(const Instruction& inst, const FrameLayout& frame) {
        // Store: [值, 地址]。
        auto source = valueRegister(*inst.operands[0], "$t0", frame);
        string operation = inst.type.kind == Kind::Char ? "sb " : "sw ";
        if (optimize) {
            auto address = dynamic_cast<const Instruction*>(inst.operands[1].get());
            if (address && address->opcode == Opcode::Alloca) {
                appendText(operation + source + ", " + to_string(frame.getObjOffset(*address)) + "($sp)");
                return;
            }
        }
        auto address = addressRegister(*inst.operands[1], "$t1", frame);
        appendText(operation + source + ", 0(" + address + ")");
    }

    void CodeGenerator::mipsCompute(const Instruction& inst, const FrameLayout& frame) {
        // 计算指令: [操作数1, 操作数2]。
        auto lhs = valueRegister(*inst.operands[0], "$t0", frame);
        if (optimize) {
            // 优化：尝试使用更高效的指令序列。
            // 除法和取模的多条指令可能再次读取 lhs，避免提前覆盖原值。
            string target = "$t2";
            if (inst.opcode == Opcode::Add || inst.opcode == Opcode::Sub || inst.opcode == Opcode::Mul) {
                target = resultRegister(inst, "$t2", frame);
            }
            auto lines = opt::lowerConstantArithmetic(inst, lhs, target);

            if (!lines.empty()) {
                for (const auto& line : lines) {
                    appendText(line);
                }
                if (inst.type.kind == Kind::Char) {
                    appendText("andi " + target + ", " + target + ", 0xFF");
                }
                storeResult(inst, target, frame);
                return;
            }
        }

        auto rhs = valueRegister(*inst.operands[1], "$t1", frame);
        auto destination = resultRegister(inst, "$t2", frame);

        string operation;
        switch (inst.opcode) {
            // fix: LLVM 的普通 add/sub 保留低 32 位，避免 MIPS 有符号溢出异常。
            case Opcode::Add: 
                operation = "addu";
                break;
            case Opcode::Sub:
                operation = "subu";
                break;
            case Opcode::Mul:
                operation = "mul";
                break;
            case Opcode::Sdiv: case Opcode::Srem:
            case Opcode::Udiv: case Opcode::Urem: {
                bool sign = inst.opcode == Opcode::Sdiv || inst.opcode == Opcode::Srem;
                bool remainder = inst.opcode == Opcode::Srem || inst.opcode == Opcode::Urem;
                appendText(string(sign ? "div " : "divu ") + lhs + ", " + rhs);
                appendText(string(remainder ? "mfhi " : "mflo ") + destination);
                break;
            }
            case Opcode::And:
                operation = "and";
                break;
            case Opcode::Or:
                operation = "or";
                break;
            default:
                break;
        }

        if (!operation.empty()) {
            appendText(operation + " " + destination + ", " + lhs + ", " + rhs);
        }

        // 计算结果是char类型，截断为8位
        if(inst.type.kind == Kind::Char) {
            appendText("andi " + destination + ", " + destination + ", 0xFF");
        }
        storeResult(inst, destination, frame);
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
            auto source = valueRegister(*inst.operands[i], "$t0", frame);
            appendText("sw " + source + ", " + to_string(4 * (i - 1)) + "($sp)");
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
        auto source = valueRegister(*inst.operands[0], "$t0", frame);
        if (optimize && inst.opcode == Opcode::Zext) {
            // char 和 bool 的生成点已经将值限制在各自的位宽内。
            storeResult(inst, source, frame);
            return;
        }

        int mask = 255; // 0xFF
        if (inst.opcode == Opcode::Zext && inst.operands[0]->type.kind == Kind::Bool) {
            mask = 1; // 0x01
        } 
        auto destination = resultRegister(inst, "$t1", frame);
        appendText("andi " + destination + ", " + source + ", " + to_string(mask));
        storeResult(inst, destination, frame);
    }

    void CodeGenerator::mipsGep(const Instruction& inst, const FrameLayout& frame) {
        // 定长数组：[基址, 0, 下标]；数组形参：[基址, 下标]。
        const Value& base = *inst.operands[0];
        const Value& index = *inst.operands.back();

        loadAddress(base, "$t0", frame);
        auto destination = resultRegister(inst, "$t2", frame);
        if (optimize) {
            if (auto constant = dynamic_cast<const ConstantInt*>(&index)) {
                long long offset = constant->value;
                if (inst.type.kind == Kind::IntPtr) {
                    offset *= 4;
                }
                if (offset >= -32768 && offset <= 32767) {
                    if (offset == 0) {
                        storeResult(inst, "$t0", frame);
                    } else {
                        appendText("addiu " + destination + ", $t0, " + to_string(offset));
                        storeResult(inst, destination, frame);
                    }
                    return;
                }
            }
        }
        auto indexReg = valueRegister(index, "$t1", frame);

        // 计算数组元素的字节偏移量
        if (inst.type.kind == Kind::IntPtr) {
            appendText("sll $t1, " + indexReg + ", 2"); // int类型每个元素占4字节
            indexReg = "$t1";
        }
        appendText("addu " + destination + ", $t0, " + indexReg);
        storeResult(inst, destination, frame);
    }

    void CodeGenerator::mipsIcmp(const Instruction& inst, const FrameLayout& frame) {
        // icmp: [操作数1, 操作数2]。
        auto lhs = valueRegister(*inst.operands[0], "$t0", frame);
        auto rhs = valueRegister(*inst.operands[1], "$t1", frame);

        string cond = inst.cond;
        string setInstr;
        if (cond == "eq") {
            setInstr = "seq";
        } else if (cond == "ne") {
            setInstr = "sne";
        } else if (cond == "slt") {
            setInstr = "slt";
        } else if (cond == "sle") {
            setInstr = "sle";
        } else if (cond == "sgt") {
            setInstr = "sgt";
        } else if (cond == "sge") {
            setInstr = "sge";
        } else if (cond == "ult") {
            setInstr = "sltu";
        } else if (cond == "ule") {
            setInstr = "sleu";
        } else if (cond == "ugt") {
            setInstr = "sgtu";
        } else if (cond == "uge") {
            setInstr = "sgeu";
        }

        auto destination = resultRegister(inst, "$t2", frame);
        appendText(setInstr + " " + destination + ", " + lhs + ", " + rhs);
        storeResult(inst, destination, frame);
    }

    bool CodeGenerator::hasPhiCopies(const BasicBlock& target) const {
        return optimize && !target.instructions.empty() && target.instructions.front()->opcode == Opcode::Phi;
    }

    void CodeGenerator::emitPhiCopies(const BasicBlock& target, const FrameLayout& frame) {
        if (!hasPhiCopies(target)) {
            return;
        }
        auto location = [&](const Value& value) -> string {
            auto inst = dynamic_cast<const Instruction*>(&value);
            if (!inst) {
                return "";
            }
            int assigned = frame.getRegister(value);
            if (assigned >= 0) {
                return opt::registerName(assigned);
            }
            return to_string(frame.getResOffset(*inst)) + "($sp)";
        };

        vector<opt::PhiCopy> copies;
        for (const auto& phi : target.instructions) {
            if (phi->opcode != Opcode::Phi) {
                break;
            }
            for (size_t i = 0; i < phi->operands.size(); i += 2) {
                // 只选取从当前前驱块进入 target 时对应的 Phi 输入
                if (phi->operands[i + 1].get() == curBlock) {
                    string from = location(*phi->operands[i]);
                    string to = location(*phi);
                    if (from != to) {
                        copies.push_back({phi.get(), phi->operands[i].get(), to, from});
                    }
                    break;
                }
            }
        }

        for (const auto& move : opt::schedulePhiCopies(std::move(copies))) {
            if (!move.destination) {
                loadValue(*move.source, "$t2", frame);
                continue;
            }
            auto source = move.source ? valueRegister(*move.source, "$t0", frame) : "$t2";
            storeResult(*move.destination, source, frame);
        }
    }

    void CodeGenerator::mipsBr(const Instruction& inst, const FrameLayout& frame, const string& functionName) {
        //只有一个操作数时，它是目标块
        if (inst.operands.size() == 1) {
            const auto& target = static_cast<const BasicBlock&>(*inst.operands[0]);
            emitPhiCopies(target, frame);
            appendText("j " + blockLabel(functionName, target));
            appendText("nop");
        }
        // 三个操作数时是 [条件, 真目标, 假目标]
        else if (inst.operands.size() == 3) {
            const Value& cond = *inst.operands[0];
            const auto& trueTarget = static_cast<const BasicBlock&>(*inst.operands[1]);
            const auto& falseTarget = static_cast<const BasicBlock&>(*inst.operands[2]);

            // 真分支紧邻当前块时，反转条件，让真分支顺序执行。
            // 跳转边若需要 Phi 复制，保留原来的独立边块，避免顺序路径误入。
            bool invert = optimize && nextBlock == &trueTarget && !hasPhiCopies(falseTarget);
            const auto& branchTarget = invert ? falseTarget : trueTarget;
            const auto& fallthrough = invert ? trueTarget : falseTarget;

            string targetLabel = blockLabel(functionName, branchTarget);
            string edgeLabel = targetLabel;
            if (hasPhiCopies(branchTarget)) {
                edgeLabel = "__opt.edge." + to_string(nextEdge++);
            }
            auto compare = dynamic_cast<const Instruction*>(&cond);
            if (compare && frame.usesBranchComparison(*compare)) {
                auto lhs = valueRegister(*compare->operands[0], "$t0", frame);
                auto rhs = valueRegister(*compare->operands[1], "$t1", frame);
                bool equal = compare->cond == "eq";
                string operation = equal != invert ? "beq " : "bne ";
                appendText(operation + lhs + ", " + rhs + ", " + edgeLabel);
            } else {
                auto reg = valueRegister(cond, "$t0", frame);
                string operation = invert ? "beq " : "bne ";
                appendText(operation + reg + ", $zero, " + edgeLabel);
            }
            appendText("nop");
            emitPhiCopies(fallthrough, frame);
            appendText("j " + blockLabel(functionName, fallthrough));
            appendText("nop");
            if (edgeLabel != targetLabel) {
                appendText(edgeLabel + ":");
                emitPhiCopies(branchTarget, frame);
                appendText("j " + targetLabel);
                appendText("nop");
            }
        }
    }

    void CodeGenerator::mipsSwitch(const Instruction& inst, const FrameLayout& frame, const string& functionName) {
        // switch: [条件, 默认目标, case1值, case1目标, case2值, case2目标, ...]
        const Value& cond = *inst.operands[0];
        const auto& defaultTarget = static_cast<const BasicBlock&>(*inst.operands[1]);

        auto reg = valueRegister(cond, "$t0", frame);
        vector<pair<string, const BasicBlock*>> edges;

        // 遍历case值和目标
        for (int i = 2; i < inst.operands.size(); i += 2) {
            const Value& caseValue = *inst.operands[i];
            const auto& caseTarget = static_cast<const BasicBlock&>(*inst.operands[i + 1]);

            auto caseReg = valueRegister(caseValue, "$t1", frame);
            string label = blockLabel(functionName, caseTarget);
            if (hasPhiCopies(caseTarget)) {
                label = "__opt.edge." + to_string(nextEdge++);
                edges.emplace_back(label, &caseTarget);
            }
            appendText("beq " + reg + ", " + caseReg + ", " + label);
            appendText("nop");
        }

        // 如果没有匹配的case，跳转到默认目标
        emitPhiCopies(defaultTarget, frame);
        appendText("j " + blockLabel(functionName, defaultTarget));
        appendText("nop");
        for (const auto& [label, target] : edges) {
            appendText(label + ":");
            emitPhiCopies(*target, frame);
            appendText("j " + blockLabel(functionName, *target));
            appendText("nop");
        }
    }
}
