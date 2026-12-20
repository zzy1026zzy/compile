#include "irOptimizer.hpp"
#include "controlFlow.hpp"
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <unordered_set>

namespace opt {
    namespace irPass {
        using Replacements = unordered_map<const Value*, ValuePtr>;

        static ValuePtr resolve(ValuePtr value, const Replacements& replacements) {
            auto it = replacements.find(value.get());
            while (it != replacements.end()) {
                value = it->second;
                it = replacements.find(value.get());
            }
            return value;
        }

        static void replaceOperands(Function& function, const Replacements& replacements) {
            for (const auto& block : function.basicBlocks) {
                // 更新每条指令对旧 Value 的引用
                for (const auto& inst : block->instructions) {
                    for (auto& operand : inst->operands) {
                        operand = resolve(operand, replacements);
                    }
                }

                // 删除已经具有替代 Value 的指令
                auto& instructions = block->instructions;
                instructions.erase(remove_if(instructions.begin(), instructions.end(),
                    [&](const auto& inst) { return replacements.count(inst.get()) != 0; }), instructions.end());
            }
        }

        static bool scalar(Kind kind) {
            return kind == Kind::Integer || kind == Kind::Char || kind == Kind::Bool;
        }

        static uint32_t bits(int value, Kind kind) {
            uint32_t result = static_cast<uint32_t>(value);
            if (kind == Kind::Char) {
                return result & 255;
            }
            if (kind == Kind::Bool) {
                return result & 1;
            }
            return result;
        }

        static ValuePtr constant(Type type, uint32_t value) {
            if (type.kind == Kind::Char) {
                value &= 255;
            } else if (type.kind == Kind::Bool) {
                value &= 1;
            }
            int64_t signedValue = value;
            if (value > INT32_MAX) {
                signedValue -= (int64_t{1} << 32);
            }
            return makeIntConstant(type, static_cast<int>(signedValue));
        }

        static bool foldable(Opcode opcode) {
            switch (opcode) {
                case Opcode::Add: case Opcode::Sub: case Opcode::Mul:
                case Opcode::Sdiv: case Opcode::Srem: case Opcode::Udiv: case Opcode::Urem:
                case Opcode::And: case Opcode::Or: case Opcode::Icmp:
                case Opcode::Zext: case Opcode::Trunc:
                    return true;
                default:
                    return false;
            }
        }

        static ValuePtr foldInstruction(const Instruction& inst) {
            if (inst.opcode == Opcode::Load) {
                auto global = dynamic_cast<const GlobalVariable*>(inst.operands[0].get());
                if (global && global->isConstant && scalar(global->type.kind)) {
                    return makeIntConstant(inst.type, global->initValue);
                }
                return nullptr;
            }
            if (!foldable(inst.opcode)) {
                return nullptr;
            }

            const auto& lhs = inst.operands[0];
            auto left = dynamic_cast<const ConstantInt*>(lhs.get());
            if (inst.opcode == Opcode::Trunc || inst.opcode == Opcode::Zext) {
                if (left) {
                    return constant(inst.type, bits(left->value, lhs->type.kind));
                }
                return nullptr;
            }
            const auto& rhs = inst.operands[1];
            auto right = dynamic_cast<const ConstantInt*>(rhs.get());
            if (!left || !right) {
                if ((inst.opcode == Opcode::Add || inst.opcode == Opcode::Sub)
                    && right && right->value == 0) {
                    return lhs;
                }
                if (inst.opcode == Opcode::Add && left && left->value == 0) {
                    return rhs;
                }
                if ((inst.opcode == Opcode::Mul || inst.opcode == Opcode::Sdiv ||
                     inst.opcode == Opcode::Udiv) && right && right->value == 1) {
                    return lhs;
                }
                if (inst.opcode == Opcode::Sub && lhs == rhs) {
                    return constant(inst.type, 0);
                }
                return nullptr;
            }

            uint32_t a = bits(left->value, lhs->type.kind);
            uint32_t b = bits(right->value, rhs->type.kind);
            int64_t sa = a;
            int64_t sb = b;
            if (a > INT32_MAX) {
                sa -= (int64_t{1} << 32);
            }
            if (b > INT32_MAX) {
                sb -= (int64_t{1} << 32);
            }
            switch (inst.opcode) {
                case Opcode::Add: return constant(inst.type, a + b);
                case Opcode::Sub: return constant(inst.type, a - b);
                case Opcode::Mul: return constant(inst.type, a * b);
                case Opcode::And: return constant(inst.type, a & b);
                case Opcode::Or: return constant(inst.type, a | b);
                case Opcode::Udiv: return b ? constant(inst.type, a / b) : nullptr;
                case Opcode::Urem: return b ? constant(inst.type, a % b) : nullptr;
                case Opcode::Sdiv:
                case Opcode::Srem:
                    if (sb == 0 || (sa == INT32_MIN && sb == -1)) {
                        return nullptr;
                    }
                    if (inst.opcode == Opcode::Sdiv) {
                        return constant(inst.type, static_cast<uint32_t>(sa / sb));
                    }
                    return constant(inst.type, static_cast<uint32_t>(sa % sb));
                case Opcode::Icmp:
                    if (inst.cond == "eq") return constant(inst.type, a == b);
                    if (inst.cond == "ne") return constant(inst.type, a != b);
                    if (inst.cond == "slt") return constant(inst.type, sa < sb);
                    if (inst.cond == "sle") return constant(inst.type, sa <= sb);
                    if (inst.cond == "sgt") return constant(inst.type, sa > sb);
                    if (inst.cond == "sge") return constant(inst.type, sa >= sb);
                    if (inst.cond == "ult") return constant(inst.type, a < b);
                    if (inst.cond == "ule") return constant(inst.type, a <= b);
                    if (inst.cond == "ugt") return constant(inst.type, a > b);
                    if (inst.cond == "uge") return constant(inst.type, a >= b);
                    return nullptr;
                default:
                    return nullptr;
            }
        }

        // 基础优化1：实现常量折叠
        bool foldConstants(Function& function) {
            ControlFlow flow(function);
            Replacements replacements;
            for (int block : flow.order) {
                for (const auto& inst : flow.blocks[block]->instructions) {
                    // 先查询操作数是否已经被其他值替换
                    for (auto& operand : inst->operands) {
                        operand = resolve(operand, replacements);
                    }

                    ValuePtr value = foldInstruction(*inst);
                    if (inst->opcode == Opcode::Phi) {
                        for (size_t i = 0; i < inst->operands.size(); i += 2) {
                            if (inst->operands[i] == inst) {
                                continue;
                            }
                            if (!value) {
                                value = inst->operands[i];
                                continue;
                            }
                            const auto* a = dynamic_cast<const ConstantInt*>(value.get());
                            const auto* b = dynamic_cast<const ConstantInt*>(inst->operands[i].get());
                            if (value != inst->operands[i] && !(a && b && a->value == b->value)) {
                                value.reset();
                                break;
                            }
                        }
                    }
                    if (value) {
                        replacements.emplace(inst.get(), value);
                    }
                }
            }
            replaceOperands(function, replacements);
            return !replacements.empty();
        }

        // 基础优化2：简化 CFG
        bool simplifyCFG(Function& function) {
            bool changed = false;
            for (const auto& block : function.basicBlocks) {
                if (block->instructions.empty()) {
                    continue;
                }
                auto& inst = block->instructions.back();
                if (inst->opcode == Opcode::Br && inst->operands.size() == 3) {
                    auto condition = dynamic_cast<const ConstantInt*>(inst->operands[0].get());
                    if (condition || inst->operands[1] == inst->operands[2]) {
                        size_t target = condition && condition->value == 0 ? 2 : 1;
                        inst = makeBr(static_pointer_cast<BasicBlock>(inst->operands[target]));
                        changed = true;
                    }
                } 
                else if (inst->opcode == Opcode::Switch) {
                    // 条件已知时，选择真正能到达的跳转目标
                    auto condition = dynamic_cast<const ConstantInt*>(inst->operands[0].get());
                    if (condition) {
                        size_t target = 1;
                        for (size_t i = 2; i < inst->operands.size(); i += 2) {
                            auto value = dynamic_cast<const ConstantInt*>(inst->operands[i].get());
                            if (value && value->value == condition->value) {
                                target = i + 1;
                                break;
                            }
                        }
                        inst = makeBr(static_pointer_cast<BasicBlock>(inst->operands[target]));
                        changed = true;
                    }
                }
            }

            // flow.order 直接用来标记可达块、遍历要修 Phi 的块
            ControlFlow flow(function);
            vector<bool> live(flow.blocks.size());
            for (int block : flow.order) {
                live[block] = true;
            }
            for (int block : flow.order) {
                unordered_map<const Value*, size_t> incoming;
                for (int pred : flow.predecessors[block]) {
                    if (live[pred]) {
                        const auto& terminator = *flow.blocks[pred]->instructions.back();
                        for (size_t target : targetOperands(terminator)) {
                            if (terminator.operands[target] == flow.blocks[block]) {
                                ++incoming[flow.blocks[pred].get()];
                            }
                        }
                    }
                }
                // 不可达前驱的边即将随块一起删除
                for (const auto& inst : flow.blocks[block]->instructions) {
                    if (inst->opcode != Opcode::Phi) {
                        break;
                    }
                    vector<ValuePtr> operands;
                    auto remaining = incoming;
                    for (size_t i = 0; i < inst->operands.size(); i += 2) {
                        auto pred = remaining.find(inst->operands[i + 1].get());
                        if (pred != remaining.end() && pred->second > 0) {
                            operands.push_back(inst->operands[i]);
                            operands.push_back(inst->operands[i + 1]);
                            --pred->second;
                        }
                    }
                    // 用筛选后的 [值, 前驱块] 替换原operands
                    inst->operands.swap(operands);
                }
            }
            // 删除不可达块
            for (size_t i = 0; i < flow.blocks.size(); ++i) {
                if (!live[i]) {
                    flow.blocks[i]->instructions.clear();
                    changed = true;
                }
            }
            function.basicBlocks.erase(remove_if(function.basicBlocks.begin(), function.basicBlocks.end(),
                [&](const auto& block) { return !live[flow.indices.at(block.get())]; }), function.basicBlocks.end());
            return changed;
        }

        // 基础优化3：删除死代码
        bool eliminateDeadCode(Function& function) {
            unordered_set<const Instruction*> live;
            vector<const Instruction*> work;
            for (const auto& block : function.basicBlocks) {
                for (const auto& inst : block->instructions) {
                    // 已知可随无用结果删除的指令，先不标记。其他指令默认保留
                    if (!foldable(inst->opcode) && inst->opcode != Opcode::Gep &&
                        inst->opcode != Opcode::Phi && inst->opcode != Opcode::Load &&
                        inst->opcode != Opcode::Alloca) {
                        live.insert(inst.get());
                        work.push_back(inst.get());
                    }
                }
            }

            // 如果一条要保留的指令引用了另一条指令的结果，就把那个定义也标记为保留
            for (size_t i = 0; i < work.size(); ++i) {
                for (const auto& operand : work[i]->operands) {
                    auto source = dynamic_cast<const Instruction*>(operand.get());
                    if (source && live.insert(source).second) {
                        work.push_back(source);
                    }
                }
            }

            bool changed = false;
            for (const auto& block : function.basicBlocks) {
                auto& instructions = block->instructions;
                auto firstDead = remove_if(instructions.begin(), instructions.end(), [&](const auto& inst) {
                    if (live.count(inst.get())) {
                        return false;
                    }
                    // 如果一条指令的结果没有被引用，且不产生副作用，就可以删除它。
                    inst->operands.clear();
                    return true;
                });
                changed |= firstDead != instructions.end();
                instructions.erase(firstDead, instructions.end());
            }
            return changed;
        }


        // Phi 将原来靠内存读写维持的变量状态，转换成不同控制流路径上的值传递关系
        // 1. 收集可以提升的 alloca，记录变量在哪些基本块被赋值。
        // 2. 根据支配边界，确定在哪些基本块创建 Phi。
        // 3. 沿支配树遍历，用 SSA 值替换原来的 load/store，并填写 Phi 的操作数。
        void promoteAllocas(Function& function) {
            ControlFlow flow(function);
            flow.buildDominators();

            vector<shared_ptr<Instruction>> allocas;
            unordered_map<const Value*, size_t> slots;

            // 第一遍：从函数入口块中收集标量 alloca，并为每个对象编号。
            for (const auto& inst : flow.blocks[0]->instructions) {
                if (inst->opcode == Opcode::Alloca && scalar(inst->type.kind)) {
                    slots.emplace(inst.get(), allocas.size());
                    allocas.push_back(inst);
                }
            }

            vector<bool> promotable(allocas.size(), true);
            vector<vector<int>> definitions(allocas.size());

            // 第二遍：检查 alloca 的所有使用，记录每个变量的 store 所在块。
            for (int block : flow.order) {
                for (const auto& inst : flow.blocks[block]->instructions) {
                    for (size_t i = 0; i < inst->operands.size(); ++i) {
                        auto slot = slots.find(inst->operands[i].get());
                        if (slot == slots.end()) {
                            continue;
                        }
                        bool load = inst->opcode == Opcode::Load && i == 0;
                        bool store = inst->opcode == Opcode::Store && i == 1;

                        // 地址只能用于直接读取或写入，否则取消提升资格。
                        if (!load && !store) {
                            promotable[slot->second] = false;
                        }
                        // store 表示变量在当前基本块产生了新的定义。
                        if (store) {
                            auto& defs = definitions[slot->second];
                            if (defs.empty() || defs.back() != block) {
                                defs.push_back(block);
                            }
                        }
                    }
                }
            }

            // 得到 definitions[i] = {entry, body}，按照支配边界放置 Phi
            using PhiSlot = pair<size_t, shared_ptr<Instruction>>;

            vector<vector<PhiSlot>> phis(flow.blocks.size());
            vector<vector<ValuePtr>> values(allocas.size());

            for (size_t slot = 0; slot < allocas.size(); ++slot) {
                if (!promotable[slot]) {
                    slots.erase(allocas[slot].get());
                    continue;
                }
                // SysY 的无初值局部变量值未定义，选择 0 作为没有到达定义时的值。
                values[slot].push_back(makeIntConstant(allocas[slot]->type, 0));
                vector<int> work = definitions[slot];
                vector<bool> hasPhi(flow.blocks.size());
                vector<bool> queued(flow.blocks.size());
                for (int block : work) {
                    queued[block] = true;
                }

                // 沿支配边界放置 Phi，直到没有新的块需要处理。
                for (size_t i = 0; i < work.size(); ++i) {
                    for (int target : flow.frontier[work[i]]) {
                        if (hasPhi[target] || target == 0) {
                            continue;
                        }
                        hasPhi[target] = true;
                        string name = "opt.phi." + to_string(slot) + "." + to_string(target);

                        // 在目标块创建 Phi，并记录在 phis[target] 中
                        phis[target].emplace_back(slot, makePhi(name, allocas[slot]->type));
                        if (!queued[target]) {
                            queued[target] = true;
                            work.push_back(target);
                        }
                    }
                }
            }

            Replacements replacements;
            auto rename = [&](auto&& visit, int block) -> void { 
                vector<size_t> pushed;

                // 当前块的 Phi 是该变量进入此块时的新定义，先压入值栈。
                for (const auto& [slot, phi] : phis[block]) {
                    values[slot].push_back(phi);
                    pushed.push_back(slot);
                }

                auto& instructions = flow.blocks[block]->instructions;

                // 扫描原有指令，删除 alloca/store，并登记 load 的替换关系。
                instructions.erase(remove_if(instructions.begin(), instructions.end(), [&](const auto& inst) {
                    if (inst->opcode == Opcode::Alloca) {
                        return slots.count(inst.get()) != 0;
                    }

                    if (inst->opcode == Opcode::Load || inst->opcode == Opcode::Store) {
                        auto address = inst->operands.back();
                        auto slot = slots.find(address.get());

                        if (slot != slots.end()) {
                            auto index = slot->second;

                            // load：直接使用值栈顶部的最新定义。
                            if (inst->opcode == Opcode::Load) {
                                replacements.emplace(inst.get(), values[index].back());
                                return false;
                            }

                            // store：把值压入值栈，作为该变量的新定义。
                            values[index].push_back(resolve(inst->operands[0], replacements));
                            pushed.push_back(index);
                            return true;
                        }
                    }
                    return false;
                }), instructions.end());

                // 遍历当前块的所有后继块，为后继块中的 Phi 填写输入。
                for (int succ : flow.successors[block]) {
                    for (const auto& [slot, phi] : phis[succ]) {
                        
                        // LLVM switch 可从同一基本块沿多条边进入同一目标。
                        const auto& terminator = *instructions.back();

                        // 检查当前块末尾的跳转指令，处理实际存在的每条边。
                        for (size_t target : targetOperands(terminator)) {
                            if (terminator.operands[target] == flow.blocks[succ]) {
                                phi->operands.push_back(values[slot].back());
                                phi->operands.push_back(flow.blocks[block]);
                            }
                        }
                    }
                }

                // 沿支配树继续递归，子块可以使用当前块产生的定义。
                for (int child : flow.children[block]) {
                    visit(visit, child);
                }

                // 当前块及其子树处理完成，恢复进入当前块之前的值栈。
                for (size_t slot : pushed) {
                    values[slot].pop_back();
                }

                // 将之前创建并填写好的 Phi 指令正式插入基本块开头。
                vector<shared_ptr<Instruction>> prefix;
                for (const auto& [slot, phi] : phis[block]) {
                    prefix.push_back(phi);
                }
                instructions.insert(instructions.begin(), prefix.begin(), prefix.end());
            };
            // 替换所有旧 load 的引用
            rename(rename, 0);
            replaceOperands(function, replacements);
        }

        // 给相同常量统一编号，其他值按对象身份编号。
        class ValueNumbers {
        public:
            size_t number(const ValuePtr& value) {
                // 常量按照类型和值编号，相同的常量共用编号。
                if (auto c = dynamic_cast<const ConstantInt*>(value.get())) {
                    auto key = make_pair(c->type.kind, c->value);
                    return constants.emplace(key, values.size() + constants.size()).first->second;
                }

                // 普通 Value 按对象地址编号，同一个对象始终使用相同编号。
                return values.emplace(value.get(), values.size() + constants.size()).first->second;
            }
        private:
            map<pair<Kind, int>, size_t> constants;
            unordered_map<const Value*, size_t> values;
        };

        // findPureFunctions：判断函数调用能不能复用
        PureFunctions findPureFunctions(const Module& module) {
            PureFunctions pure;
            for (const auto& function : module.functions) {
                pure.insert(function.get());
            }
            bool changed;
            do {
                changed = false;
                for (const auto& function : module.functions) {
                    if (!pure.count(function.get())) {
                        continue;
                    }
                    bool safe = true;

                    // 遍历函数的所有基本块，检查其中的指令是否有副作用。
                    for (const auto& block : function->basicBlocks) {
                        for (const auto& inst : block->instructions) {
                            auto op = inst->opcode;

                            // 普通算术、地址计算和控制流指令都允许。
                            if (foldable(op) || op == Opcode::Phi || op == Opcode::Gep ||
                                op == Opcode::Br || op == Opcode::Switch || op == Opcode::Ret) {
                                continue;
                            }
                            // 如果调用的函数也在纯函数集合中，允许这条调用。
                            if (op == Opcode::Call && pure.count(inst->operands[0].get())) {
                                continue;
                            }
                            // 否则，这条指令可能有副作用，不能复用。
                            safe = false;
                        }
                    }
                    if (!safe) {
                        pure.erase(function.get());
                        changed = true;
                    }
                }
            } while (changed);
            return pure;
        }

        // eliminateCommonExpressions()：判断并替换重复计算
        bool eliminateCommonExpressions(Function& function, const PureFunctions& pure) {
            ControlFlow flow(function);
            flow.buildDominators();
            ValueNumbers numbers;

            // 唯一标识符：记录每个指令的操作码、类型、条件和操作数编号
            using Key = tuple<Opcode, Kind, string, vector<size_t>>;
            map<Key, ValuePtr> available;
            Replacements replacements;

            auto visit = [&](auto&& visitBlock, int block) -> void {
                vector<Key> added;

                // 顺序扫描当前基本块中的指令，寻找可以复用的计算。
                for (const auto& inst : flow.blocks[block]->instructions) {
                    for (auto& operand : inst->operands) {
                        operand = resolve(operand, replacements);
                    }
                    const auto op = inst->opcode;

                    // 判断是否可以复用：可折叠的算术/逻辑指令、GEP 指令，或者调用纯函数的指令。
                    bool pureCall = op == Opcode::Call && scalar(inst->type.kind)
                        && pure.count(inst->operands[0].get());
                    if (!foldable(op) && op != Opcode::Gep && !pureCall) {
                        continue;
                    }
                    vector<size_t> operands;

                    // 将每个操作数转换成统一的值编号。
                    for (const auto& value : inst->operands) {
                        operands.push_back(numbers.number(value));
                    }

                    // 统一操作数的顺序，保证相同操作数的指令可以匹配。
                    if (op == Opcode::Add || op == Opcode::Mul || op == Opcode::And ||
                        op == Opcode::Or || (op == Opcode::Icmp && (inst->cond == "eq" || inst->cond == "ne"))) {
                        if (operands[0] > operands[1]) {
                            swap(operands[0], operands[1]);
                        }
                    }

                    Key key = {op, inst->type.kind, inst->cond, operands};
                    auto [entry, inserted] = available.emplace(key, inst);
                    if (inserted) {
                        added.push_back(move(key));
                    } 
                    else {
                        replacements.emplace(inst.get(), entry->second);
                    }
                }

                // 递归访问支配树的子块，子块能够使用当前块已经计算的表达式。
                for (int child : flow.children[block]) {
                    visitBlock(visitBlock, child);
                }
                // 当前块处理完成后，移除当前块新增的可复用表达式。
                for (const auto& key : added) {
                    available.erase(key);
                }
            };

            // 修改所有使用重复结果的操作数，并删除被替换的指令。
            visit(visit, 0);
            replaceOperands(function, replacements);
            return !replacements.empty();
        }

        // 复用循环头已有的入口块，只移动可以安全提前执行的指令。
        void hoistLoopInvariants(Function& function) {
            ControlFlow flow(function);
            flow.buildDominators();
            map<int, set<int>> loops;

            // 枚举函数中所有可达的基本块及其出边，寻找回边。
            for (int tail : flow.order) {
                for (int header : flow.successors[tail]) {

                    // 判断目标块是否支配当前块，以 header 为键记录对应的循环块集合
                    if (!flow.dominates(header, tail)) {
                        continue;
                    }
                    auto& loop = loops[header];
                    loop.insert(header);

                    if (loop.insert(tail).second) {
                        vector<int> work{tail};

                        // 从回边起点反向遍历所有前驱，收集循环内部的基本块。
                        for (size_t i = 0; i < work.size(); ++i) {
                            for (int pred : flow.predecessors[work[i]]) {
                                if (loop.insert(pred).second) {
                                    work.push_back(pred);
                                }
                            }
                        }
                    }
                }
            }

            // 遍历所有基本块，记录每条指令在哪个基本块中定义。
            unordered_map<const Value*, int> definingBlock;
            for (int block : flow.order) {
                for (const auto& inst : flow.blocks[block]->instructions) {
                    definingBlock.emplace(inst.get(), block);
                }
            }

            for (const auto& [header, loop] : loops) {
                int preheader = -1;

                // 遍历循环头的前驱，寻找循环外的唯一前驱块。
                for (int pred : flow.predecessors[header]) {

                    // 前驱不在循环集合中，说明它是从循环外进入的。
                    if (!loop.count(pred)) {
                        if (preheader != -1) {
                            preheader = -1;
                            break;
                        }
                        preheader = pred;
                    }
                }

                // 前置块必须存在，并且它唯一的后继必须是循环头。
                if (preheader == -1 || flow.successors[preheader].size() != 1) {
                    continue;
                }

                // 获取前置块的指令列表，准备插入外提的指令。
                auto& destination = flow.blocks[preheader]->instructions;
                bool changed;
                do {
                    changed = false;
                    for (int block : loop) {
                        // 扫描每条指令，筛选能够移动到前置块的指令。
                        auto& instructions = flow.blocks[block]->instructions;
                        auto remaining = remove_if(instructions.begin(), instructions.end(), [&](const auto& inst) {
                            auto op = inst->opcode;

                            // 只允许普通计算指令和 GEP 地址计算参与外提。
                            if (!foldable(op) && op != Opcode::Gep) {
                                return false;
                            }
                            // TODO:除法和取模可能遇到除以零，因此保守地禁止外提。
                            if (op == Opcode::Sdiv || op == Opcode::Srem || op == Opcode::Udiv || op == Opcode::Urem) {
                                return false;
                            }

                            // 检查当前指令的每一个操作数，确定其值在前置块是否已经可用。
                            for (const auto& operand : inst->operands) {
                                auto def = definingBlock.find(operand.get());
                                if (def != definingBlock.end() &&
                                    (loop.count(def->second) || !flow.dominates(def->second, preheader))) {
                                    return false;
                                }
                            }

                            // 把当前指令移动到前置块的末尾，并更新定义块的记录。
                            definingBlock[inst.get()] = preheader;
                            destination.insert(destination.end() - 1, inst);
                            changed = true;
                            return true;
                        });
                        
                        // 删除已经移动到前置块的指令
                        instructions.erase(remaining, instructions.end());
                    }
                } while (changed);
            }
        }

        void inlineSmallFunctions(Module& module) {
            // 函数内联：筛选候选函数集合
            unordered_set<const Function*> candidates;
            for (const auto& function : module.functions) {
                // 只处理单基本块函数
                if (function->basicBlocks.size() != 1 || function->name == "main") {
                    continue;
                }

                // 函数不能为空，最多包含 9 条 IR 指令，最后必须是 ret。
                const auto& instructions = function->basicBlocks.front()->instructions;
                if (instructions.empty() || instructions.size() > 9 ||
                    instructions.back()->opcode != Opcode::Ret) {
                    continue;
                }
                
                // 检查函数体中每条指令是否符合内联白名单。
                bool simple = true;
                for (const auto& inst : instructions) {
                    auto op = inst->opcode;
                    if (!foldable(op) && op != Opcode::Gep && op != Opcode::Load && op != Opcode::Ret) {
                        simple = false;
                    }
                }

                if (simple) {
                    candidates.insert(function.get());
                }
            }

            // 遍历所有调用者函数，寻找可以内联的调用点。
            size_t nextName = 0;
            for (const auto& function : module.functions) {
                Replacements replacements;

                for (const auto& block : function->basicBlocks) {
                    vector<shared_ptr<Instruction>> instructions;
                    
                    for (const auto& inst : block->instructions) {
                        // 普通指令直接放入新列表。
                        if (inst->opcode != Opcode::Call) {
                            instructions.push_back(inst);
                            continue;
                        }

                        // 从 Call 的第一个操作数获取被调用的函数对象。
                        auto callee = dynamic_cast<const Function*>(inst->operands[0].get());
                        if (!candidates.count(callee)) {
                            instructions.push_back(inst);
                            continue;
                        }

                        // 复制被调用函数的指令
                        Replacements cloned;
                        ValuePtr returned;
                        for (const auto& original : callee->basicBlocks.front()->instructions) {
                            auto copy = make_shared<Instruction>(*original);
                            for (auto& operand : copy->operands) {
                                if (auto arg = dynamic_cast<const Argument*>(operand.get())) {
                                    operand = inst->operands[arg->index + 1];
                                } else {
                                    operand = resolve(operand, cloned);
                                }
                            }
                            if (copy->opcode == Opcode::Ret) {
                                if (!copy->operands.empty()) {
                                    returned = copy->operands[0];
                                }
                                break;
                            }
                            copy->name = "opt.inline." + to_string(nextName++);
                            cloned.emplace(original.get(), copy);
                            instructions.push_back(copy);
                        }

                        // 有返回值的调用在统一替换引用时删除。
                        if (returned) {
                            replacements.emplace(inst.get(), returned);
                            instructions.push_back(inst);
                        }
                    }
                    block->instructions.swap(instructions);
                }

                // 统一替换调用结果，删除已完成内联的 Call。
                replaceOperands(*function, replacements);
            }
        }

        void simplifyValues(Function& function) {
            bool changed;
            do {
                changed = foldConstants(function);
                changed |= simplifyCFG(function);
                changed |= eliminateDeadCode(function);
            } while (changed);
        }

        void nameResults(Function& function) {
            // LLVM 的无名数字编号不能因删除指令而出现空洞。
            for (const auto& block : function.basicBlocks) {
                for (const auto& inst : block->instructions) {
                    if (!inst->name.empty() && inst->name.front() >= '0' && inst->name.front() <= '9') {
                        inst->name = "opt.v." + inst->name;
                    }
                }
            }
        }
    }

    void optimizeIR(Module& module) {
        using namespace irPass;

        // 第一阶段：逐函数清理常量、控制流和死代码，为 Mem2Reg 做准备。
        for (const auto& function : module.functions) {
            simplifyValues(*function);
            if (!function->basicBlocks.empty()) {
                // 将可提升的局部标量变量转换为 SSA 值，再清理简化后的指令。
                promoteAllocas(*function);
                simplifyValues(*function);
            }
        }

        // 第二阶段：先内联小函数，再根据内联后的函数体分析纯函数。
        inlineSmallFunctions(module);
        PureFunctions pure = findPureFunctions(module);

        // 第三阶段：逐函数进行公共表达式消除和循环优化。
        for (const auto& function : module.functions) {
            if (function->basicBlocks.empty()) {
                continue;
            }
            // 清理内联产生的指令，并复用已有的等价计算。
            simplifyValues(*function);
            eliminateCommonExpressions(*function, pure);

            // 外提循环不变量，再消除移动指令后产生的重复计算。
            hoistLoopInvariants(*function);
            eliminateCommonExpressions(*function, pure);

            // 最后进行基础清理，并修正删除指令后可能不连续的数字编号。
            simplifyValues(*function);
            nameResults(*function);
        }
    }
}
