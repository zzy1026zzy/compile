#pragma once

#include "irBuilder.hpp"
#include <stdexcept>
#include <iostream>

using namespace std;
using namespace frontend;

namespace {
    // 辅助解析printf字符串
    string decodeString(const string& word) {
        string result;
        for (int i = 1; i + 1 < word.size(); i++) {
            if (word[i] == '\\' && i + 2 < word.size() && word[i + 1] == 'n') {
                result += '\n';
                i++;
            } 
            else {
                result += word[i];
            }
        }
        return result;
    }

    // 辅助解析字符字面量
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
    
    void IRBuilder::build(const Node& root) {
        // 初始化作用域
        cur_scope_num = 1; 
        curScope = allScope[0];
        visibleSymbols.clear();
        scalarConstValues.clear();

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

    Module& IRBuilder::getModule() {
        return module;
    }

    // ------------生成LLVM IR的工具函数------------

    // 函数创建
    // FuncDef → FuncType Ident '(' [FuncFParams] ')' Block
    FunctionPtr IRBuilder::createFunc(const Node& node) {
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

            // 函数：把形参填进 LLVM-IR function 的 FuncFParams 
            auto fuctionSymbol = static_pointer_cast<FuncSymbol>(symbol);
            for(const auto& paramSymbol : fuctionSymbol->getParamSymbols()) {
                Argument arg;
                arg.name = paramSymbol->getName();
                // 区分数组和非数组参数类型
                if(paramSymbol->isArray()) {
                    arg.type.kind = (paramSymbol->getBType() == BType::INT) ? 
                                    Kind::IntPtr : Kind::CharPtr;
                } 
                else {
                    arg.type.kind = (paramSymbol->getBType() == BType::INT) ? 
                                    Kind::Integer : Kind::Char;
                }
                arg.index = function->FuncFParams.size();
                function->FuncFParams.push_back(arg);
            }
        }
        return function;
    }

    // 函数：引入lbsysy外部函数，例如 get_int、put_int 等
    FunctionPtr IRBuilder::createExternalFunc(const string& name) {
        Kind retKind;
        if (name == "get_int") {
            retKind = Kind::Integer;
        }
        else if (name == "get_char") {
            retKind = Kind::Char;
        }
        else if (name == "get_string" || name == "put_int" ||
                name == "put_char" || name == "put_string") {
            retKind = Kind::Void;
        }
        else {
            return nullptr;
        }

        auto func = make_shared<Function>();
        func->name = name;
        func->returnType.kind = retKind;
        return func;
    }

    // 基本块管理
    BlockPtr IRBuilder::createBlock(const string& name) {
        auto block = make_shared<BasicBlock>();
        block->name = name + "_" + to_string(nextBlockId++);
        return block;
    }

    void IRBuilder::startBlock(const BlockPtr& block) {
        curFunction->basicBlocks.push_back(block);
        curBlock = block;
    }

    bool IRBuilder::isBlockTerminated(const BlockPtr& block) const {
        if (block->instructions.empty()) {
            return false;
        }
        const auto op = block->instructions.back()->opcode;
        return op == Opcode::Ret || op == Opcode::Br || op == Opcode::Switch;
    }

    // 表达式辅助函数
    // 用于计算常量表达式的值，返回ConstExpResult类型
    ConstExpResult IRBuilder::evalConstExp(const Node& node) {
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
                    // fix: 常量表达式中的 ! 与运行时一致，返回 int 类型的 0 或 1。
                    else if (op == TokenType::NOT) {
                        return {result.value == 0, Kind::Integer};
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
                        case TokenType::LEFTTORIGHTTK:  
                            result = (result + rhs) * (rhs - result + 1) / 2;
                            break;
                    }
                    if (resultType == Kind::Char) {
                        result &= 0xFF; // 保证结果在0-255范围内
                    }
                }
                
                return ConstExpResult{result, resultType};
            }

            // fix: 数组长度和初值中的常量名需要读取编译期的值，不能生成 load。
            case NodeType::LVAL: {
                if (node.getChildren().size() == 1) {
                    const auto name = node.getChild(0).node2token().getWord();
                    auto symbol = findVisibleSymbol(name);
                    auto value = scalarConstValues.find(symbol.get());
                    if (value != scalarConstValues.end()) {
                        return value->second;
                    }
                }
                break;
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

    // SysY 的比较结果再次参与运算时，按 int 型的 0 或 1 使用。
    // LLVM: %result = zext i1 <value> to i32
    ValuePtr IRBuilder::emitBoolToInt(ValuePtr value) {
        if (value->type.kind != Kind::Bool) {
            return value;  // i32 和 i8 原样保留
        }

        auto inst = make_shared<Instruction>();
        inst->opcode = Opcode::Zext;
        inst->name = newValueName();
        inst->type.kind = Kind::Integer;
        inst->operands = {value};
        curBlock->instructions.push_back(inst);
        return inst;
    }

    // 命名管理
    string IRBuilder::newValueName() {
        return to_string(nextValueId++);
    }

    // ------------生成LLVM IR的核心函数------------

    // 函数定义：创建function对象，添加到module.functions
    void IRBuilder::emitFunc(const Node& node) {
        auto function = createFunc(node);
        module.functions.push_back(function);
        
        // 更新curFunction和curBlock
        curFunction = function;
        nextValueId = function->FuncFParams.size(); // 形参已经占用的编号
        nextBlockId = 0;
        auto entry = make_shared<BasicBlock>();
        entry->name = "entry";
        curFunction->basicBlocks.push_back(entry);
        curBlock = entry;

        // 将函数加入visibleSymbols集合
        if(node.getType() != NodeType::MAIN_FUNC_DEF) {
            auto symbol = curScope->findSymbol(function->name);
            symbol->setIRValue(function);
            visibleSymbols.insert(symbol.get());
        }

        // FuncDef → FuncType Ident '(' [FuncFParams] ')' Block
        enterScope();
        for (const auto& arg : curFunction->FuncFParams) {
            auto symbol = curScope->findCurSymbol(arg.name);

            // 数组形参直接获取地址，不需要生成alloca和store指令
            if(symbol->isArray()) {
                symbol->setIRValue(make_shared<Argument>(arg));
                visibleSymbols.insert(symbol.get());
                continue;
            }

            // 生成alloca指令
            auto allocaInst = emitLocalAlloca(arg.name, arg.type);

            // 生成store指令
            auto storeInst = makeStore(make_shared<Argument>(arg), allocaInst);
            curBlock->instructions.push_back(storeInst);
            
            // 参数在进入函数作用域已经可见
            symbol->setIRValue(allocaInst);
            visibleSymbols.insert(symbol.get());
        }
        const Node& body = *node.getChildren().back();
        emitBlock(body);

        // 如果是 void，且当前块为空或末尾还没有 Ret，就追加 ret void
        if (curFunction->returnType.kind == Kind::Void) {
            if (!isBlockTerminated(curBlock)) {
                auto retInst = makeRet(nullptr);
                curBlock->instructions.push_back(retInst);
            }
        }
        exitScope();

        // 清理curFunction和curBlock
        curBlock.reset();
        curFunction.reset();
    }

    void IRBuilder::emitBlock(const Node& node) {
        for (const auto& childPtr : node.getChildren()) {
            // 获取Blockitem
            auto& child = *childPtr;
            if(child.getType() != NodeType::BLOCK_ITEM) {
                continue;
            }

            if (isBlockTerminated(curBlock)) {
                // fix：继续消费作用域，但不从终结块连边。
                startBlock(createBlock("dead"));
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

    void IRBuilder::emitDecl(const Node& node) {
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
    void IRBuilder::emitDef(const Node& node) {
        string name = node.getChild(0).node2token().getWord();
        auto symbol = curScope->findCurSymbol(name);
        visibleSymbols.insert(symbol.get());

        // 在这里提前分流emitScalarDef和emitArrayDef，便于处理数组初始化
        if(symbol->isArray()) {
            emitArrayDef(node);
        } 
        else {
            emitScalarDef(node);
        }
    }

    void IRBuilder::emitScalarDef(const Node& node) {  
        string name = node.getChild(0).node2token().getWord();
        auto symbol = curScope->findCurSymbol(name);

        // 区分VarDef和ConstDef
        const bool isConst = symbol->isConst();
        const bool isStatic = symbol->isStatic();
        const auto initKind = isConst ? NodeType::CONST_INIT_VAL
                                      : NodeType::INIT_VAL;
        const auto expKind = isConst ? NodeType::CONST_EXP : NodeType::EXP;
        const auto varKind = (symbol->getBType() == BType::INT) ? 
                             Kind::Integer : Kind::Char;

        // 初始化节点：Var → Exp，Const → ConstExp
        const Node* initExp = nullptr;
        for(const auto& childPtr : node.getChildren()) {
            if(childPtr->getType() == initKind) {
                if (childPtr->getChildren().size() == 1 &&
                    childPtr->getChild(0).getType() == expKind) {
                    initExp = &childPtr->getChild(0);
                }
                break;
            }
        }

        // fix: 常量初值只求一次，同时保留给后续的 ConstExp 使用。
        int constValue = 0;
        if (isConst && initExp != nullptr) {
            constValue = evalConstExp(*initExp).value;
            scalarConstValues.emplace(symbol.get(), ConstExpResult{constValue, varKind});
        }

        // 全局变量和 static 局部变量
        if(curScope->getScopeNum() == 1 || isStatic) {
            // fix: 不同作用域的同名 static
            auto globalName = name;
            if (isStatic) {
                auto scopeId = curScope->getScopeNum();
                globalName = curFunction->name + ".s" + to_string(scopeId) + "." + name;
            }
            auto globalValue = constValue;
            if (!isConst && initExp != nullptr) {
                globalValue = evalConstExp(*initExp).value;
            }

            auto globalVar = makeGlobal(globalName, Type{varKind}, globalValue, isStatic, isConst);

            module.globalVariables.push_back(globalVar);
            symbol->setIRValue(globalVar);
        } 
        // 非静态局部变量
        else {
            // alloca指令
            auto allocaInst = emitLocalAlloca(name, Type{varKind});
            symbol->setIRValue(allocaInst);

            // 如果有初始化值，生成store指令
            if (initExp != nullptr) {
                ValuePtr initVal;
                if (isConst) {
                    auto initial = make_shared<ConstantInt>();
                    initial->type = allocaInst->type;
                    initial->value = constValue;
                    initVal = initial;
                } 
                else {
                    initVal = emitExp(*initExp);
                }

                auto storeInst = makeStore(initVal, allocaInst);
                curBlock->instructions.push_back(storeInst);
            }
        }
    }

    void IRBuilder::emitArrayDef(const Node& node) {
        string name = node.getChild(0).node2token().getWord();
        auto symbol = curScope->findCurSymbol(name);

        // 区分VarDef和ConstDef
        const bool isConst = symbol->isConst();
        const bool isStatic = symbol->isStatic();
        const auto initKind = isConst ? NodeType::CONST_INIT_VAL
                                      : NodeType::INIT_VAL;
        const auto arrayKind = (symbol->getBType() == BType::INT) ? 
                             Kind::IntArray : Kind::CharArray;
        
        
        // 获取数组大小
        int arraySize;
        arraySize = evalConstExp(node.getChild(2)).value;

        // 获取初始化值表达式列表
        // InitVal → '{' [ Exp { ',' Exp } ] '}' | StringConst
        const Node* initValNode = nullptr;
        for (const auto& childPtr : node.getChildren()) {
            if (childPtr->getType() == initKind) {
                initValNode = childPtr.get();
                break;
            }
        }

        // 初值情况一： InitVal → '{' [ Exp { ',' Exp } ] '}'
        bool hasListInit = initValNode 
                           && initValNode->getChildren().size() > 0 &&
                           initValNode->getChild(0).getType() == NodeType::TOKEN_NODE &&
                           initValNode->getChild(0).node2token().getType() == TokenType::LBRACE;

        vector<const Node*> initExps;
        if (hasListInit) {
            const auto expKind = isConst ? NodeType::CONST_EXP : NodeType::EXP;
            for (const auto& childPtr : initValNode->getChildren()) {
                if (childPtr->getType() == expKind) {
                    initExps.push_back(childPtr.get());
                }
            }
        }

        // 初值情况二： InitVal → StringConst
        const bool hasStringInit =
            initValNode &&
            !initValNode->getChildren().empty() &&
            initValNode->getChild(0).getType() == NodeType::TOKEN_NODE &&
            initValNode->getChild(0).node2token().getType() == TokenType::STRCON;

        string initBytes;
        if (hasStringInit) {
            initBytes = decodeString(initValNode->getChild(0).node2token().getWord());
        }

        // 全局变量和static局部变量
        if(curScope->getScopeNum() == 1 || isStatic) {
            // fix: 不同作用域的同名 static
            auto globalName = name;
            if (isStatic) {
                auto scopeId = curScope->getScopeNum();
                globalName = curFunction->name + ".s" + to_string(scopeId) + "." + name;
            }
            auto globalType = Type{arrayKind, arraySize};

            // 初始化数组的值
            vector<ValuePtr> initValues;
            for (int i = 0; i < arraySize; ++i) {
                auto constant  = make_shared<ConstantInt>();
                constant ->type.kind = (arrayKind == Kind::IntArray) ? 
                                        Kind::Integer : Kind::Char;
                constant->value = 0;
                
                // 字符串初始化
                if (hasStringInit) {
                    if (i < initBytes.size()) {
                        constant->value = static_cast<unsigned char>(initBytes[i]);
                    }
                }
                // 列表初始化
                else if (i < initExps.size()) {
                    constant->value = evalConstExp(*initExps[i]).value;
                }

                initValues.push_back(constant);
            }

            auto globalArray = makeGlobal(globalName, globalType, initValues, isStatic, isConst);
            module.globalVariables.push_back(globalArray);
            symbol->setIRValue(globalArray);
        } 

        // 非静态局部变量
        else {
            Kind elementKind = (arrayKind == Kind::IntArray)
                       ? Kind::Integer : Kind::Char;

            auto allocaInst = emitLocalAlloca(name, Type{arrayKind, arraySize});
            symbol->setIRValue(allocaInst);

            if(hasListInit || hasStringInit) {          

                for (int i = 0; i < arraySize; ++i) {
                    ValuePtr initValue;

                    // 初值情况一： InitVal → '{' [ Exp { ',' Exp } ] '}'
                    if(hasStringInit) {
                        auto constant = make_shared<ConstantInt>();
                        constant->type.kind = Kind::Char;
                        constant->value = static_cast<size_t>(i) < initBytes.size()
                            ? static_cast<unsigned char>(initBytes[i]) : 0;
                        initValue = constant;
                    }
                    // 初值情况二： InitVal → '{' [ Exp { ',' Exp } ] '}'
                    else if(i < initExps.size()) {
                        if (isConst) {
                            auto constInt = make_shared<ConstantInt>();
                            constInt->type.kind = elementKind;
                            constInt->value = evalConstExp(*initExps[i]).value;
                            initValue = constInt;
                        } 
                        else {
                            initValue = emitExp(*initExps[i]);
                        }
                    } 
                    else {
                        auto zeroValue  = make_shared<ConstantInt>();
                        zeroValue ->type.kind = elementKind;
                        zeroValue ->value = 0;
                        initValue = zeroValue;
                    }

                    // 生成gep指令, i32 i（indexValue）
                    auto indexValue = make_shared<ConstantInt>();
                    indexValue->type.kind = Kind::Integer;
                    indexValue->value = i;

                    auto gepInst = makeGep(newValueName(), allocaInst, indexValue);
                    curBlock->instructions.push_back(gepInst);

                    // 生成store指令
                    auto storeInst = makeStore(initValue, gepInst);
                    curBlock->instructions.push_back(storeInst);
                }
            }
        }
    }

    shared_ptr<Instruction> IRBuilder::emitLocalAlloca(
        const string& name, Type storageType) {
        auto irName = "addr." + to_string(curScope->getScopeNum()) + "." + name;
        auto allocaInst = makeAlloca(irName, storageType);

        // fix：将alloca指令插入到当前函数的入口块中，在函数开始时分配空间
        auto frontBlock = curFunction->basicBlocks.front();
        auto& instructions = frontBlock->instructions;
        auto insertPos = frontBlock->instructions.end();

        // 默认插到末尾：入口块为空，或目前只有 alloca。
        for(auto it = instructions.begin(); it != instructions.end(); ++it) {
            if ((*it)->opcode != Opcode::Alloca) {
                insertPos = it;
                break;
            }
        }
        instructions.insert(insertPos, allocaInst);
        return allocaInst;
    }
    
    // -----------生成LLVM IR的核心函数：Stmt部分------------
    void IRBuilder::emitStmt(const Node& node) {
        // 1. Stmt -> return [Exp]; 
        if (node.getChild(0).getType() == NodeType::TOKEN_NODE &&
            node.getChild(0).node2token().getType() == TokenType::RETURNTK) {

            ValuePtr returnValue;
            for (const auto& child : node.getChildren()) {
                if (child->getType() == NodeType::EXP) {
                    returnValue = emitExp(*child);
                    break;
                }
            }
            auto retInst = makeRet(returnValue);
            curBlock->instructions.push_back(retInst);
            return;
        }

        // 2. Stmt → LVal '=' Exp ';'
        if (node.getChild(0).getType() == NodeType::LVAL) {
            auto address = emitLValAddress(node.getChild(0));
            auto value = emitExp(node.getChild(2));

            auto storeInst = makeStore(value, address);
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

        // 4. Stmt → 'printf' '(' FormatString {',' Exp} ')' ';'
        if (node.getChild(0).getType() == NodeType::TOKEN_NODE &&
            node.getChild(0).node2token().getType() == TokenType::PRINTFTK) {
            emitPrintf(node);
            return;
        }

        // 5. Stmt → 'if' '(' Cond ')' Stmt1 [ 'else' Stmt2 ] (BasicBlock)
        if (node.getChild(0).getType() == NodeType::TOKEN_NODE &&
            node.getChild(0).node2token().getType() == TokenType::IFTK) {
            emitIf(node);
            return;
        }

        // 6. Stmt → 'while' '(' Cond ')' Stmt (BasicBlock)
        if (node.getChild(0).getType() == NodeType::TOKEN_NODE &&
            node.getChild(0).node2token().getType() == TokenType::WHILETK) {
            emitWhile(node);
            return;
        }

        // 7. Stmt → 'break' ';'
        if (node.getChild(0).getType() == NodeType::TOKEN_NODE &&
            node.getChild(0).node2token().getType() == TokenType::BREAKTK) {
            auto breakTarget = breakTargets.back();
            curBlock->instructions.push_back(makeBr(breakTarget));
            return;
        }

        // 8. Stmt → 'continue' ';'
        if (node.getChild(0).getType() == NodeType::TOKEN_NODE &&
            node.getChild(0).node2token().getType() == TokenType::CONTINUETK) {
            auto continueTarget = continueTargets.back();
            curBlock->instructions.push_back(makeBr(continueTarget));
            return;
        }

        // 9. Stmt → 'switch' '(' Exp ')' '{' { CaseStmt } '}'
        if (node.getChild(0).getType() == NodeType::TOKEN_NODE &&
            node.getChild(0).node2token().getType() == TokenType::SWITCHTK) {
            emitSwitch(node);
            return;
        }

        // Stmt → Exp ';'
        for (const auto& childPtr : node.getChildren()) {
            auto& child = *childPtr;
            if(child.getType() == NodeType::EXP) {
                emitExp(child);
            }
        }
    }

    void IRBuilder::emitPrintf(const Node& node) {
        const auto format = decodeString(node.getChild(2).node2token().getWord());
        vector<ValuePtr> args;
        for (const auto& child : node.getChildren()) {
            if (child->getType() == NodeType::EXP) {
                args.push_back(emitExp(*child));
            }
        }

        // printf的实现：遍历format字符串，遇到%时处理格式化输出，否则直接输出字符
        const auto putInt = createExternalFunc("put_int");
        const auto putChar = createExternalFunc("put_char");
        const auto putString = createExternalFunc("put_string");
        int nextArg = 0;
        for (int i = 0; i < format.size(); i++) {
            if (format[i] == '%' && i + 1 < format.size()) {
                const char spec = format[i + 1];
                if (spec == 'd') {
                    emitCall(putInt, {args.at(nextArg++)});
                    i++;
                    continue;
                }
                else if (spec == 'c') {
                    emitCall(putChar, {args.at(nextArg++)});
                    i++;
                    continue;
                }
                else if (spec == 's') {
                    emitCall(putString, {args.at(nextArg++)});
                    i++;
                    continue;
                }
            }

            // 处理普通字符，生成 put_char 调用
            auto constant = make_shared<midend::ConstantInt>();
            constant->value = static_cast<unsigned char>(format[i]);
            constant->type.kind = Kind::Char;
            emitCall(putChar, {constant});
        }
    }

    void IRBuilder::emitIf(const Node& node) {
        // Stmt → 'if' '(' Cond ')' Stmt1 [ 'else' Stmt2 ] (BasicBlock3)
        const bool hasElse = node.getChildren().size() > 5;
        auto thenBlock = createBlock("if_then");
        auto endBlock = createBlock("if_end");
        auto elseBlock = hasElse ? createBlock("if_else") : nullptr;

        // 生成Cond表达式的IR
        emitCond(node.getChild(2), thenBlock, hasElse ? elseBlock : endBlock);

        // Stmt1（then块）
        startBlock(thenBlock);
        emitStmt(node.getChild(4));
        if (!isBlockTerminated(curBlock)) {
            auto brToEnd = makeBr(endBlock);
            curBlock->instructions.push_back(brToEnd);
        }

        // Stmt2（else块）
        if (hasElse) {
            startBlock(elseBlock);
            emitStmt(node.getChild(6));
            if (!isBlockTerminated(curBlock)) {
                auto brToEnd = makeBr(endBlock);
                curBlock->instructions.push_back(brToEnd);
            }
        }

        // BasicBlock3 (end块)
        startBlock(endBlock);
    }

    void IRBuilder::emitWhile(const Node& node) {
        // Stmt → 'while' '(' Cond ')' Stmt
        auto condBlock = createBlock("while_cond");
        auto bodyBlock = createBlock("while_body");
        auto endBlock = createBlock("while_end");
        curBlock->instructions.push_back(makeBr(condBlock));

        // Cond：为真进入循环体，为假退出。
        startBlock(condBlock);
        emitCond(node.getChild(2), bodyBlock, endBlock);

        // Stmt：生成循环体
        startBlock(bodyBlock);
        breakTargets.push_back(endBlock);
        continueTargets.push_back(condBlock);
        emitStmt(node.getChild(4));

        if (!isBlockTerminated(curBlock)) {
            curBlock->instructions.push_back(makeBr(condBlock));
        }

        continueTargets.pop_back();
        breakTargets.pop_back();
        startBlock(endBlock);
    }

    void IRBuilder::emitSwitch(const Node& node) {
        // Stmt → 'switch' '(' Exp ')' '{' { CaseStmt } '}'
        auto switchValue = emitExp(node.getChild(2));
        auto endBlock = createBlock("switch_end");
        auto defaultBlock = endBlock;  // 默认分支指向endBlock，如果没有default分支

        // 各个case分支的容器
        vector<pair<const Node*, BlockPtr>> casesNodes;
        vector<pair<ValuePtr, BlockPtr>> cases;

        // 第一遍：收集所有case的值和对应的Block
        for (const auto& childPtr : node.getChildren()) {
            auto& child = *childPtr;
            if(child.getType() != NodeType::CASE_STMT) {
                continue;
            }

            bool isDefault = child.getChild(0).node2token().getType() == TokenType::DEFAULTTK;

            if (isDefault) {
                // 处理default分支
                defaultBlock = createBlock("switch_default");
                casesNodes.emplace_back(childPtr.get(), defaultBlock);
                continue;
            }
            else {
                // 处理case语句
                auto caseValue = emitExp(child.getChild(1));
                auto caseBlock = createBlock("switch_case");
                casesNodes.emplace_back(childPtr.get(), caseBlock);
                cases.emplace_back(caseValue, caseBlock);
            }
        }


        auto switchInst = makeSwitch(switchValue, defaultBlock, cases);
        curBlock->instructions.push_back(switchInst);

        // 第二遍：生成每个case和default的语句，建立br连接
        breakTargets.push_back(endBlock);
        for(int i = 0; i < casesNodes.size(); ++i) {
            auto& [caseNode, caseBlock] = casesNodes[i];
            startBlock(caseBlock);
            emitCaseStmt(*caseNode);

            if (!isBlockTerminated(curBlock)) {
                auto next = (i + 1 < casesNodes.size()) ? casesNodes[i + 1].second : endBlock;
                curBlock->instructions.push_back(makeBr(next));
            }
        }
        breakTargets.pop_back();
        startBlock(endBlock);
    }

    // CaseStmt → 'case' Number ':' { Stmt }
    //          | 'default' ':' { Stmt }
    void IRBuilder::emitCaseStmt(const Node& node) {

        // case/default语句的第一个stmt索引
        bool isDefault = node.getChild(0).node2token().getType() == TokenType::DEFAULTTK;
        int firstStmt = isDefault ? 2 : 3;

        for (int i = firstStmt; i < node.getChildren().size(); ++i) {
            if(isBlockTerminated(curBlock)) {
                startBlock(createBlock("dead"));
            }
            emitStmt(node.getChild(i));
        }

    }

    // -----------生成LLVM IR的核心函数：Exp部分------------
    // Cond → LOrExp
    void IRBuilder::emitCond(const Node& node, const BlockPtr& onTrue, const BlockPtr& onFalse) {
        emitLOrExp(node.getChild(0), onTrue, onFalse);
    }

    // LOrExp → LAndExp { '||' LAndExp }
    void IRBuilder::emitLOrExp(const Node& node, const BlockPtr& onTrue, const BlockPtr& onFalse) {
        const auto size = node.getChildren().size();
        for (int i = 0; i < size; i += 2) {
            const auto& child = node.getChild(i);
            
            // 最后一个LAndExp，1走onTrue, 0走onFalse
            if (i + 2 >= size) {
                emitLAndExp(child, onTrue, onFalse);
            } 
            // 其他LAndExp，1走onTrue, 0算下一个
            else {
                auto nextBlock = createBlock("lor_next");
                emitLAndExp(child, onTrue, nextBlock);
                startBlock(nextBlock);
            }
        }
    }

    // LAndExp → EqExp { '&&' EqExp }
    void IRBuilder::emitLAndExp(const Node& node, const BlockPtr& onTrue, const BlockPtr& onFalse) {
        const auto size = node.getChildren().size();
        for (int i = 0; i < size; i += 2) {
            // 从EqExp生成IR
            auto value = emitEqExp(node.getChild(i));

            // 如果value不是布尔类型，生成icmp指令进行比较
            if (value->type.kind != Kind::Bool) {
                auto zeroValue = make_shared<ConstantInt>();
                zeroValue->type = value->type;
                zeroValue->value = 0;

                // 生成icmp指令
                auto icmpInst = makeIcmp(newValueName(), "ne", value, zeroValue);
                curBlock->instructions.push_back(icmpInst);
                value = icmpInst;
            }
            
            // 最后一个EqExp，1走onTrue, 0走onFalse
            if (i + 2 >= size) {
                auto condInst = makeCondBr(value, onTrue, onFalse);
                curBlock->instructions.push_back(condInst);
            } 
            // 其他EqExp，1算下一个, 0走onFalse
            else {
                auto nextBlock = createBlock("land_next");
                auto condInst = makeCondBr(value, nextBlock, onFalse);
                curBlock->instructions.push_back(condInst);
                startBlock(nextBlock);
            }
        }
    }

    ValuePtr IRBuilder::emitEqExp(const Node& node) {
        // EqExp → RelExp { ('==' | '!=') RelExp }
        ValuePtr result = emitRelExp(node.getChild(0));
        for (int i = 1; i < node.getChildren().size(); i += 2) {
            const auto op = node.getChild(i).node2token().getType();
            ValuePtr rhs = emitRelExp(node.getChild(i + 1));
            string cond;
            switch (op) {
                case TokenType::EQL: cond = "eq"; break;
                case TokenType::NEQ: cond = "ne"; break;
                default: throw runtime_error("Unsupported equality operator");
            }

            // 生成icmp指令
            result = emitBoolToInt(result);
            rhs = emitBoolToInt(rhs);
            auto inst = makeIcmp(newValueName(), cond, result, rhs);
            curBlock->instructions.push_back(inst);
            result = inst;
        }
        return result;
    }

    ValuePtr IRBuilder::emitRelExp(const Node& node) {
        // RelExp → AddExp { ('<' | '>' | '<=' | '>=') AddExp }
        ValuePtr result = emitAddExp(node.getChild(0));
        for (int i = 1; i < node.getChildren().size(); i += 2) {
            const auto op = node.getChild(i).node2token().getType();
            ValuePtr rhs = emitAddExp(node.getChild(i + 1));
            string cond;

            // 区分char和int类型的比较，char类型使用无符号比较
            if (result->type.kind == Kind::Char) {
                switch (op) {
                    case TokenType::LSS: cond = "ult"; break;
                    case TokenType::LEQ: cond = "ule"; break;
                    case TokenType::GRE: cond = "ugt"; break;
                    case TokenType::GEQ: cond = "uge"; break;
                }
            } 
            else {
                switch (op) {
                    case TokenType::LSS: cond = "slt"; break;
                    case TokenType::LEQ: cond = "sle"; break;
                    case TokenType::GRE: cond = "sgt"; break;
                    case TokenType::GEQ: cond = "sge"; break;
                }
            }

            // 生成icmp指令
            result = emitBoolToInt(result);
            rhs = emitBoolToInt(rhs);
            auto inst = makeIcmp(newValueName(), cond, result, rhs);
            curBlock->instructions.push_back(inst);
            result = inst;
        }
        return result;
    }

    // 每一个元素对应成分的value子类构造，instruction为llvm的操作
    ValuePtr IRBuilder::emitExp(const Node& node) {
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
                auto kind = address->type.kind; 

                // 裸数组名作为实参，例如 set(a)
                if(node.getChildren().size() == 1) {
                    // 指针：直接返回地址
                    if (kind == Kind::IntPtr || kind == Kind::CharPtr) {
                        return address;
                    }
                    // 数组：返回数组首元素地址，生成Gep指令
                    if (kind == Kind::IntArray || kind == Kind::CharArray) {
                        auto zeroIndex  = make_shared<ConstantInt>();
                        zeroIndex ->value = 0;
                        zeroIndex ->type = {Kind::Integer};

                        auto gepInst = makeGep(newValueName(), address, zeroIndex);
                        curBlock->instructions.push_back(gepInst);
                        return gepInst;
                    }
                }

                // 普通标量，或者a[i]
                auto loadInst = makeLoad(newValueName(), address);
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

    ValuePtr IRBuilder::emitUnaryExp(const Node& node) {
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
                inst->opcode = Opcode::Icmp;
                inst->type.kind = Kind::Bool;
                inst->operands = {value, zero};
                inst->cond = "eq";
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

        // UnaryExp → Ident '(' [FuncRParams] ')'
        // 函数调用的处理
        if (node.getChildren().size() >= 3 &&
            node.getChild(0).getType() == NodeType::TOKEN_NODE &&
            node.getChild(0).node2token().getType() == TokenType::IDENFR) {

            // 获取函数的llvm IR对象，检查是否是内置函数
            string funcName = node.getChild(0).node2token().getWord();
            auto function = createExternalFunc(funcName);
            if (!function) {
                auto funcSymbol = findVisibleSymbol(funcName);
                function = dynamic_pointer_cast<Function>(funcSymbol->getIRValue());
            }

            // 处理函数参数 FuncRParams
            vector<ValuePtr> args;
            if (node.getChildren().size() == 4) {
                const auto& paramsNode = node.getChild(2);
                for (const auto& paramPtr : paramsNode.getChildren()) {
                    if (paramPtr->getType() == NodeType::EXP) {
                        args.push_back(emitExp(*paramPtr));
                    }
                }
            }

            // 生成调用指令 Call
            return emitCall(function, args);
        }
        return nullptr;
    }

    ValuePtr IRBuilder::emitCall(const FunctionPtr& function,
                            const vector<ValuePtr>& args) {
        // 生成调用指令 Call
        auto inst = make_shared<Instruction>();
        inst->opcode = Opcode::Call;
        inst->type = function->returnType;
        if (inst->type.kind != Kind::Void) {
            inst->name = newValueName();
        }
        inst->operands.push_back(function);
        inst->operands.insert(inst->operands.end(), args.begin(), args.end());
        curBlock->instructions.push_back(inst);
        return inst;
    }

    ValuePtr IRBuilder::emitAddExp(const Node& node) {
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

    ValuePtr IRBuilder::emitMulExp(const Node& node) {
        // MulExp: Mul 或 Div 或 Rem 或 LEFTTORIGHTTK
        // LEFTTORIGHTTK: a->b = (a+b)*(b-a+1)/2
        // cout << "emitMulExp\n";
        ValuePtr result = emitExp(node.getChild(0));
        for (int i = 1; i < node.getChildren().size(); i += 2) {
            string op = node.getChild(i).node2token().getWord();
            ValuePtr rhs = emitExp(node.getChild(i + 1));

            // a = result
            // b = rhs
            if(op == "->") {
                // cout << "emit op == -> \n";
                // inst1 = result+rhs
                auto inst1 = make_shared<Instruction>();
                inst1->operands.push_back(result);
                inst1->operands.push_back(rhs);
                inst1->name = newValueName();
                inst1->type.kind = result->type.kind;
                inst1->opcode = Opcode::Add;
                curBlock->instructions.push_back(inst1);

                // inst2 = rhs-result
                auto inst2 = make_shared<Instruction>();
                inst2->operands.push_back(rhs);
                inst2->operands.push_back(result);
                inst2->name = newValueName();
                inst2->type.kind = result->type.kind;
                inst2->opcode = Opcode::Sub;
                curBlock->instructions.push_back(inst2);

                // inst3 = inst2 + 1
                auto oneValue = make_shared<ConstantInt>();
                oneValue ->type.kind = result->type.kind;
                oneValue ->value = 1;

                auto inst3 = make_shared<Instruction>();
                inst3->operands.push_back(inst2);
                inst3->operands.push_back(oneValue);
                inst3->name = newValueName();
                inst3->type.kind = result->type.kind;
                inst3->opcode = Opcode::Add;
                curBlock->instructions.push_back(inst3);

                // inst4 = inst1 * inst3
                auto inst4 = make_shared<Instruction>();
                inst4->operands.push_back(inst1);
                inst4->operands.push_back(inst3);
                inst4->name = newValueName();
                inst4->type.kind = result->type.kind;
                inst4->opcode = Opcode::Mul;
                curBlock->instructions.push_back(inst4);

                // inst5 = inst4 / 2
                auto twoValue = make_shared<ConstantInt>();
                twoValue ->type.kind = result->type.kind;
                twoValue ->value = 2;

                auto inst5 = make_shared<Instruction>();
                inst5->operands.push_back(inst4);
                inst5->operands.push_back(twoValue);
                inst5->name = newValueName();
                inst5->type.kind = result->type.kind;
                inst5->opcode = Opcode::Sdiv;
                curBlock->instructions.push_back(inst5);

                result = inst5;
                continue;
            }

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

    // 数组阶段补 a[i] 的地址计算
    ValuePtr IRBuilder::emitLValAddress(const Node& node) {
        string name = node.getChild(0).node2token().getWord();
        auto base = findVisibleSymbol(name)->getIRValue();

        if (node.getChildren().size() == 1) {
            return base;
        }

        // 生成GEP指令，计算数组元素的地址
        auto indexValue = emitExp(node.getChild(2));
        auto gepInst = makeGep(newValueName(), base, indexValue);
        curBlock->instructions.push_back(gepInst);
        return gepInst;
    }

    // ------------scope管理----------------
    void IRBuilder::enterScope() {
        curScope = allScope.at(cur_scope_num++);
    }
    void IRBuilder::exitScope() {
        curScope = curScope->getParScope();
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
}
