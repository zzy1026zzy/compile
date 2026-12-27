#include <vector>
#include <string>
#include <string_view>
#include <unordered_set>

#include "frontend/ast.hpp"
#include "smeAnalyzer.hpp"

using namespace std;
using namespace frontend;

namespace midend {
    SemAnalyser::SemAnalyser(shared_ptr<SymbolList> symbolList)
        : cur_scope(symbolList) {
    }

    // 遍历分派
    void SemAnalyser::analyze(Node& node) {        
        switch(node.getType()) {
            case NodeType::COMP_UNIT:
                push_scope();
                analyzeChildren(node);
                pop_scope();
                break;

            case NodeType::BLOCK:
                push_scope();
                analyzeChildren(node);
                pop_scope();
                break;

            case NodeType::CONST_DECL:
                visitConstDecl(node);
                break;

            case NodeType::VAR_DECL:
                visitVarDecl(node);
                break;

            case NodeType::FUNC_DEF:
                visitFuncDef(node);
                break;

            case NodeType::MAIN_FUNC_DEF:
                visitMainFuncDef(node);
                break;

            case NodeType::STMT:
                visitStmt(node);
                break;

            case NodeType::EXP:
            case NodeType::COND:
                visitExp(node);
                break;

            case NodeType::LVAL:
                visitLVal(node);
                break;
            
            case NodeType::TOKEN_NODE:
                break;

            default:
                analyzeChildren(node);
                break;
        }
    }

    void SemAnalyser::analyzeChildren(Node& node) {
        for (const auto& child : node.getChildren()) {
            analyze(*child);
        }
    }

    const vector<shared_ptr<SymbolList>>& SemAnalyser::getAllScopes() const {
        return allScopes;
    }

    // scope管理
    void SemAnalyser::push_scope() {
        // 创建并进入新的作用域
        if(cur_scope == nullptr) {
            cur_scope_num = 1;
            cur_scope = make_shared<SymbolList>(nullptr, cur_scope_num);
        } 
        else {
            cur_scope_num++;
            cur_scope = make_shared<SymbolList>(cur_scope, cur_scope_num);
        }
        allScopes.push_back(cur_scope);
    }

    void SemAnalyser::pop_scope() {
        // 退出当前作用域
        if(cur_scope != nullptr) {
            cur_scope = cur_scope->getParScope();
        }
    }

    // 语义分析：解析核心语法成分
    void SemAnalyser::visitConstDecl(Node& node) {
        // fix: 从Btype节点，继续获取INTTK或CHARTK
        Token typeToken = node.getChild(1).getChild(0).node2token();
        BType btype = typeToken.getType() == TokenType::INTTK ? BType::INT : BType::CHAR;

        // 匹配一个或多个ConstDef
        for (const auto& child : node.getChildren()) {
            if (child->getType() == NodeType::CONST_DEF) {
                // fix: 获取是否是数组, 改为使用子节点node数
                Token arrayToken = child->getChildren().size() > 1
                    ? child->getChild(1).node2token()
                    : Token(TokenType::EOFTK, "", -1);
                bool is_array = arrayToken.getType() == TokenType::LBRACK;

                // 创建symbol
                Token identToken = child->getChild(0).node2token();
                int DeclLine = identToken.getLine();

                Symbol symbol(identToken.getWord(), DeclLine, btype, 
                    false, true, false, is_array);
                cur_scope->addSymbol(make_shared<Symbol>(symbol));
                visitInitializer(*child);
            }
        }
    }

    void SemAnalyser::visitVarDecl(Node& node) {
        // VarDef获取是否是static
        Token staToken = node.getChild(0).node2token();
        bool is_static = staToken.getType() == TokenType::STATICTK;

        // 获取Btype
        BType btype;
        if (is_static) {
            Token typeToken = node.getChild(1).getChild(0).node2token();
            btype = typeToken.getType() == TokenType::INTTK ? BType::INT : BType::CHAR;
        } 
        else {
            Token typeToken = node.getChild(0).getChild(0).node2token();
            btype = typeToken.getType() == TokenType::INTTK ? BType::INT : BType::CHAR;
        }
        
        //匹配一个或多个VarDef
        for (const auto& child : node.getChildren()) {
            if (child->getType() == NodeType::VAR_DEF) {
                // 获取是否是数组
                Token arrayToken = child->getChildren().size() > 1
                    ? child->getChild(1).node2token()
                    : Token(TokenType::EOFTK, "", -1);
                bool is_array = arrayToken.getType() == TokenType::LBRACK;

                // 创建symbol
                Token identToken = child->getChild(0).node2token();
                int DeclLine = identToken.getLine();
                
                Symbol symbol(identToken.getWord(), DeclLine, btype, 
                    false, false, is_static, is_array);
                cur_scope->addSymbol(make_shared<Symbol>(symbol));
                visitInitializer(*child);
            }
        }
    }

    // 分析声明中的数组长度和初始化表达式
    void SemAnalyser::visitInitializer(Node& node) {
        if (node.getType() == NodeType::CONST_DEF
            || node.getType() == NodeType::VAR_DEF) {
            bool is_array = node.getChildren().size() > 1
                && node.getChild(1).node2token().getType() == TokenType::LBRACK;
            if (is_array) {
                ExprInfo lengthType = visitExp(node.getChild(2));
                // e类错误：数组长度必须是int类型的表达式
                if (lengthType.is_valid
                    && (lengthType.type != BType::INT || lengthType.is_array)) {
                    Errors.addError(getNodeLine(node.getChild(2)), 'e');
                }
            }
        }
        if (node.getType() == NodeType::EXP || node.getType() == NodeType::CONST_EXP) {
            visitExp(node);
            return;
        }
        for (const auto& child : node.getChildren()) {
            if ((node.getType() == NodeType::CONST_DEF
                || node.getType() == NodeType::VAR_DEF)
                && child->getType() == NodeType::CONST_EXP) {
                continue;
            }
            visitInitializer(*child);
        }
    }

    void SemAnalyser::visitFuncDef(Node& node) {
        // 函数：在上一层的cur_scope中添加函数符号
        Token typeToken = node.getChild(0).getChild(0).node2token();
        BType funcType = (typeToken.getType() == TokenType::INTTK) ? BType::INT : 
                         (typeToken.getType() == TokenType::CHARTK) ? BType::CHAR :
                         BType::VOID;
        int DeclLine = typeToken.getLine();

        // 创建symbol
        Token identToken = node.getChild(1).node2token();
        auto funcSymbol = make_shared<FuncSymbol>(identToken.getWord(), DeclLine, funcType,
            true, false, false, false);
        cur_scope->addSymbol(funcSymbol);

        // 函数返回值：用栈保存外层返回类型
        BType oldReturnType = returnType;
        returnType = funcType;

        // 函数作用域，cur_scope++
        push_scope();
        for(auto & child : node.getChildren()) {
            // 处理函数参数
            if(child->getType() == NodeType::FUNC_F_PARAMS) {
                visitFuncFParam(*child, *funcSymbol);
            }
            else if(child->getType() == NodeType::BLOCK) {
                analyzeChildren(*child);
                // g类错误：有返回值的函数缺少返回语句
                if (funcType != BType::VOID && !hasReturn(*child)) {
                    Errors.addError(child->getChild(child->getChildren().size() - 1).node2token().getLine(), 'g');
                }
            }
        }
        pop_scope();
        returnType = oldReturnType;
    }

    void SemAnalyser::visitMainFuncDef(Node& node) {
        // main函数返回int
        BType oldReturnType = returnType;
        returnType = BType::INT;
        push_scope();
        for (auto & child : node.getChildren()) {
            if (child->getType() == NodeType::BLOCK) {
                analyzeChildren(*child);
                // g类错误：有返回值的函数缺少返回语句
                if (!hasReturn(*child)) {
                    Errors.addError(child->getChild(child->getChildren().size() - 1).node2token().getLine(), 'g');
                }
            }
        }
        pop_scope();
        returnType = oldReturnType;
    }

    void SemAnalyser::visitFuncFParam(Node& node, FuncSymbol& funcSymbol) {
        // node是FUNC_F_PARAMS，包含n个FUNC_F_PARAM
        for(auto & child : node.getChildren()) {
            if(child->getType() == NodeType::FUNC_F_PARAM) {
                // 获取参数类型
                Token typeToken = child->getChild(0).getChild(0).node2token();
                BType bType = typeToken.getType() == TokenType::INTTK ? BType::INT : BType::CHAR;
                int DeclLine = typeToken.getLine();

                // 获取是否是数组
                Token arrayToken = child->getChildren().size() > 2
                    ? child->getChild(2).node2token()
                    : Token(TokenType::EOFTK, "", -1);
                bool is_array = arrayToken.getType() == TokenType::LBRACK;

                // 创建symbol
                Token identToken = child->getChild(1).node2token();
                Symbol symbol(identToken.getWord(), DeclLine, 
                    bType, false, false, false, is_array);
                cur_scope->addSymbol(make_shared<Symbol>(symbol));

                // 添加到函数符号的参数列表（检测d,e类错误）
                funcSymbol.addParamSymbol(make_shared<Symbol>(symbol));
            }
        }
    }

    // 语义分析：Stmt 系列
    void SemAnalyser::visitStmt(Node& node) {
        if (node.getChildren().empty()) {
            return;
        }
        Node& first = node.getChild(0);

        // 赋值：检查LVal常量，类型是否匹配
        if (first.getType() == NodeType::LVAL) {
            visitAssignStmt(node);
            return;
        }

        // 关键字语句分类解析
        if (first.getType() == NodeType::TOKEN_NODE) {
            Token token = first.node2token();
            switch (token.getType()) {
                // 解析if语句
                case TokenType::IFTK:
                    visitIfStmt(node);
                    break;
                // 解析while语句
                case TokenType::WHILETK:
                    visitWhileStmt(node);
                    break;
                // 解析switch语句
                case TokenType::SWITCHTK:
                    visitSwitchStmt(node);
                    break;
                // 解析break语句
                case TokenType::BREAKTK:
                    // m类错误：在非循环块中使用break语句
                    if (loopDepth == 0 && switchDepth == 0) {
                        Errors.addError(token.getLine(), 'm');
                    }
                    break;
                // 解析continue语句
                case TokenType::CONTINUETK:
                    // m类错误：在非循环块中使用continue语句
                    if (loopDepth == 0) {
                        Errors.addError(token.getLine(), 'm');
                    }
                    break;
                // 解析return语句
                case TokenType::RETURNTK:
                    visitReturnStmt(node);
                    break;
                // 解析printf语句
                case TokenType::PRINTFTK:
                    visitPrintfStmt(node);
                    break;
                // 解析for语句
                case TokenType::FORTK:
                    visitForStmt(node);
                    break;
                default:
                    analyzeChildren(node);
                    break;
            }
            return;
        }

        // 表达式语句或语句块
        if (first.getType() == NodeType::BLOCK) {
            analyze(first);
        }
        else if (first.getType() == NodeType::EXP) {
            visitExp(first);
        }
    }

    // Stmt → 'for' '(' [ForStmt] ';' [Cond] ';' [ForStmt] ')' Stmt
    void SemAnalyser::visitForStmt(Node& node) {
        for(auto& child : node.getChildren()) {
            if(child->getType() == NodeType::FOR_STMT) {
                visitAssignStmt(*child);
            }
            else if(child->getType() == NodeType::COND) {
                visitExp(*child);
            }
            else if(child->getType() == NodeType::STMT) {
                loopDepth++;
                analyze(*child);
                loopDepth--;
            }
        }
    }

    // Stmt → LVal '=' Exp ';'
    void SemAnalyser::visitAssignStmt(Node& node) {
        Node& lval = node.getChild(0);
        ExprInfo leftType = checkWritableLVal(lval);
        ExprInfo rightType = visitExp(node.getChild(2));

        // e类错误：赋值语句左右类型不匹配
        if (leftType.is_valid && rightType.is_valid && !isSameExpType(leftType, rightType)) {
            Errors.addError(getNodeLine(lval), 'e');
        }
    }

    // Stmt → 'if' '(' Cond ')' Stmt [ 'else' Stmt ]
    void SemAnalyser::visitIfStmt(Node& node) {
        for (const auto& child : node.getChildren()) {
            if (child->getType() == NodeType::COND) {
                visitExp(*child);
            }
            else if (child->getType() == NodeType::STMT) {
                analyze(*child);
            }
        }
    }

    // Stmt → 'while' '(' Cond ')' Stmt
    void SemAnalyser::visitWhileStmt(Node& node) {
        visitExp(node.getChild(2));
        loopDepth++;
        analyze(node.getChild(4));
        loopDepth--;
    }

    // Stmt → 'switch' '(' Exp ')' '{' { CaseStmt } '}'
    void SemAnalyser::visitSwitchStmt(Node& node) {
        ExprInfo switchType = visitExp(node.getChild(2));
        // e类错误：switch表达式必须是int或char基本类型
        if (switchType.is_valid
            && (switchType.is_array || switchType.type == BType::VOID)) {
            Errors.addError(getNodeLine(node.getChild(2)), 'e');
        }
        unordered_set<string> caseValues;
        bool hasDefault = false;
        switchDepth++;
        for (auto & child : node.getChildren()) {
            if (child->getType() != NodeType::CASE_STMT) {
                continue;
            }
            Token caseToken = child->getChild(0).node2token();
            if (caseToken.getType() == TokenType::DEFAULTTK) {
                // n类错误：switch语句中default分支重复
                if (hasDefault) {
                    Errors.addError(caseToken.getLine(), 'n');
                }
                hasDefault = true;
            }
            else {
                Token numberToken = child->getChild(1).getChild(0).node2token();
                // n类错误：switch语句中case常量重复
                if (!caseValues.insert(numberToken.getWord()).second) {
                    Errors.addError(caseToken.getLine(), 'n');
                }
                BType numberType = numberToken.getType() == TokenType::CHARCON
                    ? BType::CHAR : BType::INT;
                ExprInfo caseType = {numberType, false, true};

                // e类错误：switch表达式与case常量类型不匹配
                if (!isSameExpType(switchType, caseType)) {
                    Errors.addError(numberToken.getLine(), 'e');
                }
            }
            analyze(*child);
        }
        switchDepth--;
    }

    // Stmt → 'return' [Exp] ';'
    void SemAnalyser::visitReturnStmt(Node& node) {
        Token token = node.getChild(0).node2token();
        // 读取返回值
        bool hasExp = node.getChildren().size() > 2
            && node.getChild(1).getType() == NodeType::EXP;

        // f类错误：无返回值的函数存在不匹配的return语句
        if (returnType == BType::VOID && hasExp) {
            Errors.addError(token.getLine(), 'f');
        }
        else if (hasExp) {
            ExprInfo expType = visitExp(node.getChild(1));
            ExprInfo funcType = {returnType, false, true};
            // e类错误：函数返回值类型不匹配
            if (expType.is_valid && !isSameExpType(expType, funcType)) {
                Errors.addError(token.getLine(), 'e');
            }
        }

        // e类错误：有返回值的函数return类型不匹配
        else if (returnType != BType::VOID) {
            Errors.addError(token.getLine(), 'e');
        }
    }

    // Stmt → 'printf' '(' StringConst { ',' Exp } ')' ';'
    void SemAnalyser::visitPrintfStmt(Node& node) {
        Token token = node.getChild(0).node2token();
        vector<ExprInfo> formatTypes;
        string format = node.getChild(2).node2token().getWord();

        // 解析格式字符串
        for (int i = 0; i + 1 < format.size(); i++) {
            if (format[i] == '%' && format[i + 1] == 'd') {
                formatTypes.push_back({BType::INT, false, true});
            }
            else if (format[i] == '%' && format[i + 1] == 'c') {
                formatTypes.push_back({BType::CHAR, false, true});
            }
            else if (format[i] == '%' && format[i + 1] == 's') {
                formatTypes.push_back({BType::CHAR, true, true});
            }
        }
        int expIndex = 0;
        for (int i = 3; i < node.getChildren().size(); i++) {
            if (node.getChild(i).getType() != NodeType::EXP) {
                continue;
            }
            ExprInfo expType = visitExp(node.getChild(i));

            // e类错误：printf格式字符串与表达式类型不匹配
            if (expIndex < formatTypes.size() && expType.is_valid
                && !isSameExpType(expType, formatTypes[expIndex])) {
                Errors.addError(getNodeLine(node.getChild(i)), 'e');
            }
            expIndex++;
        }

        // l类错误：printf格式字符串与表达式个数不匹配
        if (expIndex != formatTypes.size()) {
            Errors.addError(token.getLine(), 'l');
        }
    }

    // 语义分析：表达式部分
    // 分派表达式解析
    ExprInfo SemAnalyser::visitExp(Node& node) {
        switch (node.getType()) {
            case NodeType::EXP:        // Exp → AddExp
            case NodeType::COND:       // Cond → LOrExp
            case NodeType::CONST_EXP:  // ConstExp → AddExp
                return node.getChildren().empty()
                    ? ExprInfo{BType::INT, false, false}
                    : visitExp(node.getChild(0));
            case NodeType::LVAL:
                return visitLVal(node);
            case NodeType::NUMBER: {
                Token token = node.getChild(0).node2token();
                return {token.getType() == TokenType::CHARCON ? BType::CHAR : BType::INT,
                    false, true};
            }
            case NodeType::PRIMARY_EXP:
                if (node.getChildren().empty()) {
                    return {BType::INT, false, false};
                }
                if (node.getChildren().size() == 3) {
                    return visitExp(node.getChild(1));
                }
                return visitExp(node.getChild(0));
            case NodeType::UNARY_EXP:
                return visitUnaryExp(node);
            case NodeType::MUL_EXP:    // MulExp → UnaryExp { ('*'|'/'|'%') UnaryExp }
            case NodeType::ADD_EXP:    // AddExp → MulExp { ('+'|'-') MulExp }
            case NodeType::REL_EXP:    // RelExp → AddExp { ('<'|'>'|'<='|'>=') AddExp }
            case NodeType::EQ_EXP:     // EqExp → RelExp { ('=='|'!=') RelExp }
            case NodeType::LAND_EXP:   // LAndExp → EqExp { '&&' EqExp }
            case NodeType::LOR_EXP:    // LOrExp → LAndExp { '||' LAndExp }
                return visitBinaryExp(node);
            default:
                return node.getChildren().empty()
                    ? ExprInfo{BType::INT, false, false}
                    : visitExp(node.getChild(0));
        }
    }

    // 获取左值表达式类型
    // LVal → Ident [ '[' Exp ']' ]
    ExprInfo SemAnalyser::visitLVal(Node& node) {
        Token identToken = node.getChild(0).node2token();
        auto symbol = cur_scope->findSymbol(identToken.getWord());

        // c类错误：未定义的名字
        if (symbol == nullptr) {
            Errors.addError(identToken.getLine(), 'c');
            return {BType::INT, false, false};
        }

        // e类错误：不能将函数名作为变量或数组使用
        if (symbol->isFunc()) {
            Errors.addError(identToken.getLine(), 'e');
            return {symbol->getBType(), false, false};
        }

        bool hasIndex = node.getChildren().size() > 1;

        // e类错误：不能将非数组类型变量进行数组访问
        if (hasIndex && !symbol->isArray()) {
            Errors.addError(identToken.getLine(), 'e');
            return {symbol->getBType(), false, false};
        }
        if (hasIndex) {
            ExprInfo indexType = visitExp(node.getChild(2));
            // e类错误：数组下标必须是int类型
            if (indexType.is_valid && (indexType.type != BType::INT || indexType.is_array)) {
                Errors.addError(identToken.getLine(), 'e');
                return {symbol->getBType(), false, false};
            }
        }
        return {symbol->getBType(), symbol->isArray() && !hasIndex, true};
    }

    // 检查需要修改值的左值
    ExprInfo SemAnalyser::checkWritableLVal(Node& node) {
        ExprInfo type = visitLVal(node);
        Token identToken = node.getChild(0).node2token();
        auto symbol = cur_scope->findSymbol(identToken.getWord());

        // h类错误：不能改变常量的值
        if (symbol != nullptr && symbol->isConst()) {
            Errors.addError(identToken.getLine(), 'h');
        }
        return type;
    }

    // 获取一元表达式类型
    ExprInfo SemAnalyser::visitUnaryExp(Node& node) {
        // UnaryExp → PrimaryExp
        if (node.getChildren().size() == 1) {
            return visitExp(node.getChild(0));
        }

        // UnaryExp → Ident '(' [FuncRParams] ')'
        if (isFuncCall(node)) {
            return visitFuncCall(node);
        }

        // UnaryExp → UnaryOp UnaryExp
        if (node.getChildren().size() == 2) {
            ExprInfo expType = visitExp(node.getChild(1));

            // e类错误：数组不能参与一元运算
            if (expType.is_array) {
                Errors.addError(getNodeLine(node.getChild(0)), 'e');
                expType.is_valid = false;
            }
            if (node.getChild(0).getType() == NodeType::UNARY_OP
                && node.getChild(0).getChild(0).node2token().getType() == TokenType::NOT) {
                expType.type = BType::INT;
            }
            return expType;
        }

        // UnaryExp → BType '(' Exp ')'
        if (node.getChildren().size() == 4
            && node.getChild(1).getType() == NodeType::BTYPE) {
            ExprInfo expType = visitExp(node.getChild(3));
            // e类错误：显式类型转换的操作数必须是int或char基本类型
            if (expType.is_valid && (expType.is_array || expType.type == BType::VOID)) {
                Errors.addError(node.getChild(1).getChild(0).node2token().getLine(), 'e');
                expType.is_valid = false;
            }
            return {node.getChild(1).getChild(0).node2token().getType() == TokenType::CHARTK
                ? BType::CHAR : BType::INT, false, expType.is_valid};
        }
        
        return {BType::INT, false, false};
    }

    // UnaryExp → Ident '(' [FuncRParams] ')'
    ExprInfo SemAnalyser::visitFuncCall(Node& node) {
        // UnaryExp: 查找符号表，获取符号信息
        Token identToken = node.getChild(0).node2token();
        const string& name = identToken.getWord();
        auto symbol = cur_scope->findSymbol(name);

        if (symbol == nullptr || !symbol->isFunc()) {
            // e类错误：误用变量名调用函数
            if (symbol != nullptr) {
                Errors.addError(identToken.getLine(), 'e');
            }

            // 运行库函数不加入用户符号表，但可以直接调用
            if (name == "get_int") {
                return {BType::INT, false, true};
            }
            if (name == "get_char") {
                return {BType::CHAR, false, true};
            }
            if (name == "get_string") {
                return {BType::CHAR, true, true};
            }
            if (name == "put_int" || name == "put_char"
                || name == "put_str" || name == "put_string") {
                return {BType::VOID, false, true};
            }
            // c类错误：未定义的名字
            if (symbol == nullptr) {
                Errors.addError(identToken.getLine(), 'c');
            }
            return {BType::INT, false, false};
        }
        auto funcSymbol = static_pointer_cast<FuncSymbol>(symbol);
        ExprInfo result = {funcSymbol->getBType(), false, true};

        // fix：先分析实参，保证嵌套函数调用中的错误也能被检查
        vector<ExprInfo> expTypes;
        for(auto & child : node.getChildren()) {
            if(child->getType() == NodeType::FUNC_R_PARAMS) {
                for (auto & paramChild : child->getChildren()) {
                    if(paramChild->getType() == NodeType::EXP) {
                        expTypes.push_back(visitExp(*paramChild));
                    }
                }
            }
        }

        // d类错误：函数调用参数个数不匹配
        if (funcSymbol->getParamSymbols().size() != expTypes.size()) {
            Errors.addError(identToken.getLine(), 'd');
            return result;
        }

        const auto& paramSymbols = funcSymbol->getParamSymbols();
        for (int paramIndex = 0; paramIndex < expTypes.size(); paramIndex++) {
            ExprInfo expType = expTypes[paramIndex];
            if (!expType.is_valid) {
                continue;
            }

            // e类错误：函数调用参数类型不匹配
            if (expType.type != paramSymbols[paramIndex]->getBType()
                || expType.is_array != paramSymbols[paramIndex]->isArray()) {
                Errors.addError(identToken.getLine(), 'e');
            }
        }
        return result;
    }

    // 获取二元表达式类型
    ExprInfo SemAnalyser::visitBinaryExp(Node& node) {
        if (node.getChildren().empty()) {
            return {BType::INT, false, false};
        }
        ExprInfo result = visitExp(node.getChild(0));

        // 关系、相等、逻辑表达式
        bool logical = node.getType() == NodeType::REL_EXP 
            || node.getType() == NodeType::EQ_EXP
            || node.getType() == NodeType::LAND_EXP 
            || node.getType() == NodeType::LOR_EXP;
            
        // 连续匹配多个 op + 右端项
        for (int i = 1; i < node.getChildren().size(); i += 2) {
            if (i + 1 >= node.getChildren().size()) {
                break;
            }
            ExprInfo right = visitExp(node.getChild(static_cast<int>(i + 1)));

            // e类错误：表达式运算类型不匹配
            if (result.is_valid && right.is_valid
                && (result.is_array || right.is_array || result.type != right.type)) {
                Errors.addError(node.getChild(static_cast<int>(i)).node2token().getLine(), 'e');
                result.is_valid = false;
            }
            if (logical) {
                result.type = BType::INT;
            }
            result.is_array = false;
        }
        return result;
    }

    // 判断两个表达式的类型是否完全一致
    bool SemAnalyser::isSameExpType(const ExprInfo& exp1, const ExprInfo& exp2) {
        return exp1.is_valid && exp2.is_valid && exp1.type == exp2.type
            && exp1.is_array == exp2.is_array;
    }

    bool SemAnalyser::isFuncCall(Node& node) {
        return node.getType() == NodeType::UNARY_EXP && node.getChildren().size() > 1
            && node.getChild(0).getType() == NodeType::TOKEN_NODE
            && node.getChild(0).node2token().getType() == TokenType::IDENFR
            && node.getChild(1).getType() == NodeType::TOKEN_NODE
            && node.getChild(1).node2token().getType() == TokenType::LPARENT;
    }

    // 判断表达式末尾是否存在return语句
    bool SemAnalyser::hasReturn(Node& node) {
        const auto& children = node.getChildren();
        if (children.size() < 3) {
            return false;
        }

        for (int i = static_cast<int>(node.getChildren().size()) - 2; i >= 1; i--) {
            Node& item = node.getChild(i);
            if (item.getType() != NodeType::BLOCK_ITEM || item.getChildren().empty()) {
                continue;
            }
            Node& stmt = item.getChild(0);
            return stmt.getType() == NodeType::STMT && !stmt.getChildren().empty()
                && stmt.getChild(0).getType() == NodeType::TOKEN_NODE
                && stmt.getChild(0).node2token().getType() == TokenType::RETURNTK;
        }
        return false;
    }

    // 获取Node第一个单词行号
    int SemAnalyser::getNodeLine(Node& node) {
        if (node.getType() == NodeType::TOKEN_NODE) {
            return node.node2token().getLine();
        }
        for (auto & child : node.getChildren()) {
            int line = getNodeLine(*child);
            if (line >= 0) {
                return line;
            }
        }
        return -1;
    }

    void SemAnalyser::output(ostream& os) const {
        for(const auto& scope : allScopes) {
            for(const auto& symbol : scope->getSymbolsList()) {
                os << scope->getScopeNum() << " "
                     << symbol->getName() << " "
                     << symbol->makeSymbolType() << endl;
            }
        }
    }

    ostream& operator<<(ostream& os, SymbolType symbolType) {
        string_view symbolTypeStr[] = {
        #define X(symbolType) #symbolType,
            SYMBOL_TYPE_LIST
        #undef X
        };
        
        // 把枚举值转化成整数，可以用数组下标，要求顺序一致
        auto index = static_cast<int>(symbolType);
        if(index >= 0 && index < 15) {
            os << symbolTypeStr[index];
        }
        return os;
    }
}
