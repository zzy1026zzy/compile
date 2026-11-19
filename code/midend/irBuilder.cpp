#pragma once

#include "irBuilder.hpp"
#include <stdexcept>

using namespace std;
using namespace frontend;

namespace {
    int decodeCharLiteral(const string& word) {
        if (word.size() == 3) {
            return static_cast<unsigned char>(word[1]);
        }
        if (word.size() == 4 && word[1] == '\\') {
            switch (word[2]) {
                case 'n': return '\n';
                case 't': return '\t';
                case 'r': return '\r';
                case '0': return '\0';
                case '\\': return '\\';
                case '\'': return '\'';
            }
        }
        throw runtime_error("Unsupported character literal: " + word);
    }
}

namespace midend {
    
    void IRBuilder::build(const frontend::Node& root) {
        // 初始化作用域
        cur_scope_num = 1; 
        curScope = allScope[0];
        visibleSymbols.clear();

        for(const auto& childPtr : root.getChildren()) {
            if(childPtr->getType() == NodeType::DECL) {
                emitDecl(*childPtr);
            }
        }

        for (const auto& childPtr : root.getChildren()) {
            if(childPtr->getType() == NodeType::FUNC_DEF || 
                childPtr->getType() == NodeType::MAIN_FUNC_DEF) {
                emitFunc(*childPtr);
            }
        }
    }

    const Module& IRBuilder::getModule() const {
        return module;
    }

    // ------------生成LLVM IR的工具函数------------
    shared_ptr<Function> IRBuilder::createFunc(const frontend::Node& node) {
        auto function = make_shared<Function>();
        if (node.getType() == NodeType::MAIN_FUNC_DEF) {
            function->name = "main";
            function->returnType.kind = Kind::Integer;
        } 
        else {
            function->name = node.getChild(1).node2token().getWord ();
            auto symbol = curScope->findSymbol(function->name);
            switch (symbol->getBType()) {
                case BType::INT:
                    function->returnType.kind = Kind::Integer;
                    break;
                case BType::VOID:
                    function->returnType.kind = Kind::Void;
                    break;
                case BType::CHAR:
                    function->returnType.kind = Kind::Char;
                    break;
            }
        }
        return function;
    }

    // 用于计算常量表达式的值，返回ConstExpResult类型
    ConstExpResult IRBuilder::evalConstExp(const frontend::Node& node) {
        switch(node.getType()) {
            case NodeType::EXP:
            case NodeType::CONST_EXP:
                return evalConstExp(node.getChild(0));

            case NodeType::UNARY_EXP: {
                const auto& first = node.getChild(0);
                // UnaryExp → PrimaryExp
                if (node.getChildren().size() == 1) {
                    return evalConstExp(first);
                }

                // UnaryExp → UnaryOp UnaryExp
                if (first.getType() == NodeType::UNARY_OP) {
                    auto result = evalConstExp(node.getChild(1));
                    auto op = first.getChild(0).node2token().getType();
                    if (op == TokenType::PLUS) {
                        return result;
                    } 
                    else if (op == TokenType::MINU) {
                        result.value = -result.value;
                        if (result.kind == Kind::Char) {
                            // 保证结果在0-255范围内
                            result.value = static_cast<unsigned>(result.value) & 0xFF; 
                        }
                        return result;
                    }
                }

                // UnaryExp → '(' BType ')' UnaryExp
                if (node.getChildren().size() == 4 &&
                    node.getChild(1).getType() == NodeType::BTYPE) {
                    auto result = evalConstExp(node.getChild(3)); // 被转换的表达式
                    auto type = node.getChild(1).getChild(0).node2token().getType();

                    if (type == TokenType::CHARTK) {
                        result.value = result.value & 0xff;
                        result.kind = Kind::Char;
                    } 
                    else {
                        result.kind = Kind::Integer;
                    }
                    return result;
                }
                break;
            }

            case NodeType::PRIMARY_EXP:
                // PrimaryExp → '(' Exp ')' | Number | LVal
                if (node.getChildren().size() == 3) {
                    return evalConstExp(node.getChild(1));
                }
                return evalConstExp(node.getChild(0));
            
            case NodeType::ADD_EXP:
            case NodeType::MUL_EXP: {
                const auto lhs = evalConstExp(node.getChild(0));
                int result = lhs.value;
                Kind resultType = lhs.kind;
                
                for (int i = 1; i < node.getChildren().size(); i += 2) {
                    const auto op = node.getChild(i).node2token().getType();
                    const int rhs = evalConstExp(node.getChild(i + 1)).value;
                    switch (op) {
                        case TokenType::PLUS: result += rhs; break;
                        case TokenType::MINU: result -= rhs; break;
                        case TokenType::MULT: result *= rhs; break;
                        case TokenType::DIV:  result /= rhs; break;
                        case TokenType::MOD:  result %= rhs; break;
                    }
                    if (resultType == Kind::Char) {
                        result &= 0xFF; // 保证结果在0-255范围内
                    }
                }
                
                return ConstExpResult{result, resultType};
            }

            case NodeType::NUMBER: {
                const auto token = node.getChild(0).node2token();
                if (token.getType() == TokenType::INTCON) {
                    return {stoi(token.getWord()), Kind::Integer};
                }
                return {decodeCharLiteral(token.getWord()), Kind::Char};
            }
        }
        throw runtime_error("Unsupported constant expression");
    }

    string IRBuilder::newValueName() {
        return to_string(nextValueId++);
    }

    // ------------生成LLVM IR的核心函数------------
    void IRBuilder::emitFunc(const frontend::Node& node) {
        // 创建function对象，添加到module.functions
        auto function = make_shared<Function>();
        function = createFunc(node);
        module.functions.push_back(function);
        
        // 更新curFunction和curBlock
        curFunction = function;
        nextValueId = 0;
        auto entry = make_shared<BasicBlock>();
        entry->name = "entry";
        curFunction->basicBlocks.push_back(entry);
        curBlock = entry;

        // 进入符号作用域
        enterScope();
        const Node& body = *node.getChildren().back();
        emitBlock(body);
        exitScope();

        // 清理curFunction和curBlock
        curBlock.reset();
        curFunction.reset();
    }

    void IRBuilder::emitBlock(const frontend::Node& node) {
        for (const auto& childPtr : node.getChildren()) {
            // 获取Blockitem
            auto& child = *childPtr;
            if(child.getType() != NodeType::BLOCK_ITEM) {
                continue;
            }
            auto& item = child.getChild(0);

            // 遍历Blockitem的子节点，分别处理DECL和STMT
            if(item.getType() == NodeType::DECL) {
                emitDecl(item);
            } 
            else if(item.getType() == NodeType::STMT) {
                emitStmt(item);
            }
        }
    }

    void IRBuilder::emitDecl(const frontend::Node& node) {
        // Decl → ConstDecl | VarDecl
        // 遍历Decl的子节点，处理ConstDecl和VarDecl
        for (const auto& childPtr : node.getChildren()) {
            auto& child = *childPtr;
            for (const auto& defPtr : child.getChildren()) {
                auto& def = *defPtr;
                if(def.getType() != NodeType::VAR_DEF &&
                    def.getType() != NodeType::CONST_DEF) {
                    continue;
                }
                emitDef(def);
            }
        }
    }
    
    // VarDef → Ident [ '[' ConstExp ']' ] [ '=' InitVal ]
    // ConstDef → Ident [ '[' ConstExp ']' ] '=' ConstInitVal
    void IRBuilder::emitDef(const frontend::Node& node) {
        string name = node.getChild(0).node2token().getWord();
        auto symbol = curScope->findCurSymbol(name);
        visibleSymbols.insert(symbol.get());

        // 区分VarDef和ConstDef
        const bool isConst = symbol->isConst();
        const auto initKind = isConst ? NodeType::CONST_INIT_VAL
                                      : NodeType::INIT_VAL;

        // 获取InitExp
        const frontend::Node* initExp = nullptr;
        for(const auto& childPtr : node.getChildren()) {
            if(childPtr->getType() == initKind) {
                initExp = &childPtr->getChild(0);
                break;
            }
        }

        // 区分全局变量和局部变量
        if(curScope->getScopeNum() == 1) {
            // 全局变量: Globle指令
            auto globalVar = make_shared<GlobalVariable>();
            globalVar->name = name;
            globalVar->isConstant = isConst;
            globalVar->type.kind = (symbol->getBType() == BType::INT) ? 
                                    Kind::Integer : Kind::Char;
            globalVar->initValue = initExp ? evalConstExp(*initExp).value : 0;

            module.globalVariables.push_back(globalVar);
            symbol->setIRValue(globalVar);
        } 
        else {
            // 局部变量: alloca指令
            auto allocaInst = make_shared<Instruction>();
            allocaInst->name = newValueName();
            allocaInst->opcode = Opcode::Alloca;
            allocaInst->type.kind = (symbol->getBType() == BType::INT) ? 
                                    Kind::Integer : Kind::Char;

            curBlock->instructions.push_back(allocaInst);
            symbol->setIRValue(allocaInst);

            // 如果有初始化值，生成store指令
            if (initExp != nullptr) {
                ValuePtr initVal;
                if (isConst) {
                    auto initial = make_shared<ConstantInt>();
                    initial->type = allocaInst->type;
                    initial->value = evalConstExp(*initExp).value;
                    initVal = initial;
                } else {
                    initVal = emitExp(*initExp);
                }
                auto storeInst = make_shared<Instruction>();
                storeInst->opcode = Opcode::Store;
                storeInst->type.kind = initVal->type.kind;
                storeInst->operands = {initVal, allocaInst};

                curBlock->instructions.push_back(storeInst);
            }
        }
    }
    
    void IRBuilder::emitStmt(const frontend::Node& node) {
        // 1. Stmt -> return [Exp]; 
        if (node.getChild(0).getType() == NodeType::TOKEN_NODE &&
            node.getChild(0).node2token().getType() == frontend::TokenType::RETURNTK) {

            auto retInst = make_shared<Instruction>();
            retInst->opcode = Opcode::Ret;
            retInst->type = curFunction->returnType;

            // return可能包含Exp子节点
            for (const auto& childPtr : node.getChildren()) {
                if (childPtr->getType() == NodeType::EXP) {
                    retInst->operands.push_back(emitExp(*childPtr));
                    break;
                }
            }
            curBlock->instructions.push_back(retInst);
            return;
        }

        // 2. Stmt → LVal '=' Exp ';'
        if (node.getChild(0).getType() == NodeType::LVAL) {
            auto address = emitLValAddress(node.getChild(0));
            auto value = emitExp(node.getChild(2));

            auto storeInst = make_shared<Instruction>();
            storeInst->opcode = Opcode::Store;
            storeInst->type = value->type;
            storeInst->operands = {value, address};
            curBlock->instructions.push_back(storeInst);
            return;
        }

        // 3. Stmt → Block
        if (node.getChild(0).getType() == NodeType::BLOCK) {
            enterScope();
            emitBlock(node.getChild(0));
            exitScope();
            return;
        }

        // 4. Stmt → Exp ';'
        for (const auto& childPtr : node.getChildren()) {
            auto& child = *childPtr;
            if(child.getType() == NodeType::EXP) {
                emitExp(child);
            }
            // 其他类型的语句处理可以在这里添加
        }
    }

    // 每一个元素对应成分的value子类构造，instruction为llvm的操作
    ValuePtr IRBuilder::emitExp(const frontend::Node& node) {
        switch (node.getType()) {
            case NodeType::EXP: {
                return emitExp(node.getChild(0));
            } 

            case NodeType::NUMBER: {
                const auto token = node.getChild(0).node2token();
                auto constant = make_shared<ConstantInt>();
                if (token.getType() == TokenType::INTCON) {
                    constant->value = stoi(token.getWord());
                    constant->type.kind = Kind::Integer;
                } else {
                    constant->value = decodeCharLiteral(token.getWord());
                    constant->type.kind = Kind::Char;
                }
                return constant;
            }

            // 表达式中使用 LVal：从变量地址读取值，生成 load 指令
            case NodeType::LVAL: {
                auto address = emitLValAddress(node);

                auto loadInst = make_shared<Instruction>();
                loadInst->opcode = Opcode::Load;
                loadInst->operands = {address};
                loadInst->type = address->type;
                loadInst->name = newValueName();
                curBlock->instructions.push_back(loadInst);
                return loadInst;
            }

            // PrimaryExp → '(' Exp ')' | Number | LVal
            case NodeType::PRIMARY_EXP:
                if (node.getChildren().size() == 3) {
                    return emitExp(node.getChild(1));
                }
                return emitExp(node.getChild(0));

            case NodeType::UNARY_EXP:
                return emitUnaryExp(node);

            case NodeType::ADD_EXP:
                return emitAddExp(node);

            case NodeType::MUL_EXP:
                return emitMulExp(node);

            default:
                return nullptr;
        }
    }

    ValuePtr IRBuilder::emitUnaryExp(const frontend::Node& node) {
        // UnaryExp → PrimaryExp
        if (node.getChildren().size() == 1) {
            return emitExp(node.getChild(0));
        }

        // UnaryExp → UnaryOp UnaryExp
        if (node.getChild(0).getType() == NodeType::UNARY_OP) {
            const auto op = node.getChild(0).getChild(0).node2token().getType();
            auto value = emitExp(node.getChild(1));
            // '+' 加法直接返回 value
            if (op == TokenType::PLUS) {
                return value;
            }

            auto zero = make_shared<ConstantInt>();
            zero->value = 0;
            zero->type = value->type;
            auto inst = make_shared<Instruction>();
            inst->name = newValueName();

            // '-' 生成减法指令，0 - value
            if (op == TokenType::MINU) {
                inst->opcode = Opcode::Sub;
                inst->type = value->type;
                inst->operands = {zero, value};
                curBlock->instructions.push_back(inst);
                return inst;
            }

            // '!' 测试 x 是否为零，再把 i1 扩展成 int
            if (op == TokenType::NOT) {
                inst->opcode = Opcode::IcmpEq;
                inst->type.kind = Kind::Bool;
                inst->operands = {value, zero};
                curBlock->instructions.push_back(inst);

                auto result = make_shared<Instruction>();
                result->opcode = Opcode::Zext;
                result->type.kind = Kind::Integer;
                result->name = newValueName();
                result->operands = {inst};
                curBlock->instructions.push_back(result);
                return result;
            }
        }

        // UnaryExp → '(' BType ')' UnaryExp
        if (node.getChildren().size() == 4 &&
            node.getChild(1).getType() == NodeType::BTYPE) {
            auto value = emitExp(node.getChild(3));   // 先生成被转换的值
            auto token = node.getChild(1).getChild(0).node2token().getType();
            Kind target = (token == TokenType::CHARTK) ? Kind::Char : Kind::Integer;

            if (value->type.kind == target) {
                return value;
            }

            // Char转Int用Zext，Int转Char用Trunc
            auto inst = make_shared<Instruction>();
            inst->opcode = (target == Kind::Char) ? Opcode::Trunc : Opcode::Zext;
            inst->type.kind = target; 
            inst->name = newValueName();
            inst->operands = {value}; 
            curBlock->instructions.push_back(inst);
            return inst;
        }
        return nullptr;
    }

    // TODO: 数组在这里补 a[i] 的地址计算。
    ValuePtr IRBuilder::emitLValAddress(const frontend::Node& node) {
        string name = node.getChild(0).node2token().getWord();
        return findVisibleSymbol(name)->getIRValue();
    }

    shared_ptr<Symbol> IRBuilder::findVisibleSymbol(const string& name) {
        for (auto scope = curScope; scope; scope = scope->getParScope()) {
            auto symbol = scope->findCurSymbol(name);
            if (symbol && visibleSymbols.count(symbol.get())) {
                return symbol;
            }
        }
        throw runtime_error("No visible IR symbol: " + name);
    }

    ValuePtr IRBuilder::emitAddExp(const frontend::Node& node) {
        // AddExp: Add 或 Sub
        ValuePtr result = emitExp(node.getChild(0));
        for (int i = 1; i < node.getChildren().size(); i += 2) {
            string op = node.getChild(i).node2token().getWord();
            ValuePtr rhs = emitExp(node.getChild(i + 1));

            auto inst = make_shared<Instruction>();

            // operands[0],[1] 分别为左右操作数
            inst->operands.push_back(result);
            inst->operands.push_back(rhs);
            inst->name = newValueName();
            inst->type.kind = result->type.kind;
            if (op == "+") {
                inst->opcode = Opcode::Add;
            } 
            else if (op == "-") {
                inst->opcode = Opcode::Sub;
            }            

            curBlock->instructions.push_back(inst);
            result = inst;
        }
        return result;
    }

    ValuePtr IRBuilder::emitMulExp(const frontend::Node& node) {
        // MulExp: Mul 或 Div 或 Rem
        ValuePtr result = emitExp(node.getChild(0));
        for (int i = 1; i < node.getChildren().size(); i += 2) {
            string op = node.getChild(i).node2token().getWord();
            ValuePtr rhs = emitExp(node.getChild(i + 1));

            auto inst = make_shared<Instruction>();

            // operands[0],[1] 分别为左右操作数
            inst->operands.push_back(result);
            inst->operands.push_back(rhs);
            inst->name = newValueName();
            inst->type.kind = result->type.kind;

            // 需要区分int有符号和char无符号的除法和取余
            if (op == "*") {
                inst->opcode = Opcode::Mul;
            } 
            else if (op == "/") {
                if (inst->type.kind == Kind::Integer) {
                    inst->opcode = Opcode::Sdiv; // 使用有符号除法
                } 
                else {
                    inst->opcode = Opcode::Udiv; // 使用无符号除法
                }
            }            
            else if (op == "%") {
                if (inst->type.kind == Kind::Integer) {
                    inst->opcode = Opcode::Srem; // 使用有符号取余
                } 
                else {
                    inst->opcode = Opcode::Urem; // 使用无符号取余
                }
            }

            curBlock->instructions.push_back(inst);
            result = inst;
        }
        return result;
    }

    // ------------scope管理----------------
    void IRBuilder::enterScope() {
        curScope = allScope.at(cur_scope_num++);
    }
    void IRBuilder::exitScope() {
        curScope = curScope->getParScope();
    }
}