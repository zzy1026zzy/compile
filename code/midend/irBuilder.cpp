#pragma once

#include "irBuilder.hpp"

using namespace std;
using namespace frontend;

namespace midend {
    
    void IRBuilder::build(const frontend::Node& root) {
        // 初始化作用域
        cur_scope_num = 1; 
        curScope = allScope[0];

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
        const Node& body = node.getChild(node.getChildren().size() - 1);
        emitBlock(body);
        exitScope();

        // 清理curFunction和curBlock
        curBlock.reset();
        curFunction.reset();
    }

    void IRBuilder::emitBlock(const frontend::Node& node) {
        for (const auto& childPtr : node.getChildren()) {
            auto& child = *childPtr;
            if(child.getType() != NodeType::BLOCK_ITEM) {
                continue;
            }
            auto& item = child.getChild(0);

            // 遍历block_item的子节点，分别处理DECL和STMT
            if(item.getType() == NodeType::DECL) {
                emitDecl(item);
            } 
            else if(item.getType() == NodeType::STMT) {
                emitStmt(item);
            }
        }
    }

    void IRBuilder::emitDecl(const frontend::Node& node) {
        for (const auto& childPtr : node.getChildren()) {
            auto& child = *childPtr;
            if(child.getType() != NodeType::VAR_DECL) {
                continue;
            }
            // VAR_DECL一个或多个VAR_DEF
            for (const auto& varDefPtr : child.getChildren()) {
                auto& varDef = *varDefPtr;
                if(varDef.getType() != NodeType::VAR_DEF) {
                    continue;
                }
                // VAR_DEF: 标识符 + 可选初始化值
                emitVarDef(varDef);
            }
        }
    }

    void IRBuilder::emitVarDef(const frontend::Node& node) {
        // TODO: 处理初始化值和 CONST_DECL
        string name = node.getChild(0).node2token().getWord();
        auto symbol = curScope->findSymbol(name);

        // 区分全局变量和局部变量
        if(curScope->getScopeNum() == 1) {
            // 全局变量: Globle指令
            auto globalVar = make_shared<GlobalVariable>();
            globalVar->name = name;
            globalVar->type.kind = (symbol->getBType() == BType::INT) ? 
                                    Kind::Integer : Kind::Char;
            module.globalVariables.push_back(globalVar);
            symbol->setIRValue(globalVar);
        } 
        else {
            // 局部变量: alloca指令
            auto allocaInst = make_shared<Instruction>();
            allocaInst->name = name;
            allocaInst->opcode = Opcode::Alloca;
            allocaInst->type.kind = (symbol->getBType() == BType::INT) ? 
                                    Kind::Integer : Kind::Char;
            curBlock->instructions.push_back(allocaInst);
            symbol->setIRValue(allocaInst);
        }
    }
    
    void IRBuilder::emitStmt(const frontend::Node& node) {
        // return [Exp]; 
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

        // Exp;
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
                auto value = make_shared<ConstantInt>();
                value->type.kind = Kind::Integer;
                value->name = node.getChild(0).node2token().getWord();
                value->value = stoi(value->name);
                return value;
            }

            // LVal = Exp ; store指令
            case NodeType::LVAL: {
                string name = node.getChild(0).node2token().getWord();
                auto symbol = curScope->findSymbol(name);
                auto address = symbol->getIRValue();

                auto loadInst = make_shared<Instruction>();
                loadInst->opcode = Opcode::Load;
                loadInst->operands.push_back(address);
                loadInst->type.kind = (symbol->getBType() == BType::INT) ? 
                                    Kind::Integer : Kind::Char;
                loadInst->name = newValueName();
                curBlock->instructions.push_back(loadInst);
                return loadInst;
            }

            case NodeType::PRIMARY_EXP:
                return emitExp(node.getChild(0));

            case NodeType::UNARY_EXP:
                if (node.getChildren().size() == 1) {
                    return emitExp(node.getChild(0));
                }
                return nullptr;

            case NodeType::ADD_EXP:
                return emitAddExp(node);

            case NodeType::MUL_EXP:
                return emitMulExp(node);

            default:
                return nullptr;
        }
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
        // MulExp: Mul 或 Div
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
            if (op == "*") {
                inst->opcode = Opcode::Mul;
            } 
            else if (op == "/") {
                inst->opcode = Opcode::Div;
            }            

            curBlock->instructions.push_back(inst);
            result = inst;
        }
        return result;
    }

    // scope管理
    void IRBuilder::enterScope() {
        curScope = allScope.at(cur_scope_num++);
    }
    void IRBuilder::exitScope() {
        curScope = curScope->getParScope();
    }
}