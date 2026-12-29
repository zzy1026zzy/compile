# SYSY编译器使用说明

这是2026年北航计算机学院的编译原理实验部分，整体使用C++语法实现
项目很大一部分架构参考了资料里的example-sysy-CPP，优化部分主要在/code/opt目录下
从词法分析到llvm生成的部分是考试重点，可以认真理解手搓一下
目标代码生成和代码优化主要是问答方面的要求
不得不说有了codex之后搓这个是真的省了很多事
感谢遇到了很好的助教和老师，期末上机体验十分的顺畅~

### 运行指令

解压后，输入放在 `./testfile.txt`

```powershell
cd code
cmake -B build -S . -G Ninja
cmake --build build
& '.\build\Compiler.exe'

# 优化前后的版本
& '.\build\Compiler.exe' --dump-opt
```

### 编译器输出

`main.cpp` 后半部分用注释标出了本阶段的输出：

- 词法分析输出：`lexer.txt`
- 语法分析输出：`parser.txt`
- 语义分析输出：`symbol.txt`
- llvm输出：`llvm_ir.txt`
- mips输出：`mips.txt`
- 错误输出：发现已处理错误时写入 `error.txt`。

### 1、词法分析部分

**整体思路**

`main.cpp` 读取 `testfile.txt` 中的源程序字符串，构造 `Lexer`，通过 `scan_all()` 逐字符扫描源程序，最后调用 `get_tokenList()` 获取 Token 序列，交给语法分析。

- `frontend/token.hpp/cpp` 定义 `TokenType`、关键字表和运算符表，以及 Token 类。每个 Token 保存类型、单词内容和所在行号，供语法分析和错误处理使用。通过宏统一定义三类 Token，自动生成枚举、查找表和输出名称。
- `frontend/lexer.hpp/cpp` 中的 `Lexer` 保存源程序、当前位置 `curPos`、行号 `lineNum` 及 `tokenList`，通过 `peek_char(offset)` 查看指定偏移处的字符，`adv_char()` 推进扫描位置。扫描到换行符时更新行号。
- `scan_all()` 反复调用 `scan_token()`，将识别出的 Token 加入序列，直到读到 `EOFTK`。`scan_token()` 先调用 `skip_white()` 和 `skip_comment()` 跳过空白及注释，后者使用 `is_line_comment` 和 `is_para_comment` 记录扫描状态，分别处理两类注释。随后根据当前字符分派到对应的识别函数。

**单词识别的核心函数**

- `read_ident_or_key()` 连续读取字母、数字和下划线，并通过 `reservedWords` 查表。例如 `int` 为 `INTTK`，`integer` 为 `IDENFR`。
- `read_number()` 连续读取数字字符，构造 `INTCON` 类型的 Token。
- `read_char()` 和 `read_string()` 分别以单引号和双引号为界读取字符及字符串常量，保留引号和转义字符等原始内容，供后续阶段分析和求值。
- `read_op_or_delim()` 查询 `opWords`，按照最长匹配原则识别运算符和分隔符，根据表中最长运算符的长度由长到短尝试匹配，例如优先匹配 `>=`，其次匹配 `>`。遇到单独的 `&` 或 `|` 时记录 a 类错误，并按对应的逻辑运算符继续分析。

语义分析通过后，`main.cpp` 遍历 Token 序列（省略 `EOFTK`），输出 `lexer.txt`。

### 2、语法分析部分

**整体思路**

`main.cpp` 获得词法分析生成的 `vector<Token>` 后，构造 `Parser` 并调用 `parseCompUnit()`。采用递归下降法，从文法的开始符号 `CompUnit` 出发，自顶向下匹配各级文法成分，构建 AST，供后续语义分析和中间代码生成使用。

- `frontend/parser.hpp/cpp` 中的 `Parser` 维护 Token 序列以及当前位置，通过 `peek()`、`match()` 向前查看和判断 Token，`advance()` 消耗当前 Token，`expect()` 匹配指定类型的 Token。`parseToken()` 将匹配到的 Token 封装为叶节点。`isDecl()`、`isFuncDef()`、`isAssignStmt()` 等函数用于判断当前文法分支。例如通过后续是否存在左小括号区分 `int a;` 和 `int f()`。
- `frontend/ast.hpp/cpp` 中的 `Node` 保存 `NodeType` 和子节点序列，`TokenNode` 额外保存具体的 Token。通过 `NODE_TYPES` 统一定义非终结符的类型及输出名称。各个 `parse` 函数创建相应类型的节点，再按照文法顺序递归解析并通过 `addChild()` 添加子节点。语义分析和 IRBuilder 可通过 `getChild()` 获取对应成分。

**递归下降的核心函数**

- **函数部分**由 `parseCompUnit()` 按 `CompUnit → {Decl} {FuncDef} MainFuncDef` 依次解析全局声明、普通函数定义和主函数定义。
  - `parseFuncDef()` 解析函数类型、名称、形参表和函数体，`parseMainFuncDef()` 处理主函数。
  - `parseFuncFParams()` 循环调用 `parseFuncFParam()` 解析包括数组形参在内的形参表，`parseFuncRParams()` 则解析实参表达式列表。
- **声明部分**由 `parseDecl()` 区分常量声明和变量声明，分别调用 `parseConstDecl()` 和 `parseVarDecl()`。
  - `parseConstDef()`、`parseVarDef()` 处理标识符、可选数组长度及初值，外层声明函数处理逗号分隔的多个定义。
  - `parseConstInitVal()` 和 `parseInitVal()` 根据文法分别解析常量表达式或普通表达式初值、花括号内的初始化列表以及字符串初值。

- **语句和类型部分**中，`parseBlock()` 在一对花括号内反复调用 `parseBlockItem()`，每个块项可根据文法解析为声明或语句。`parseBType()`、`parseFuncType()` 分别解析基本类型及函数返回类型。
  - `parseStmt()` 通过 `isAssignStmt()` 和关键字判断语句类型，调用 `parseAssignStmt()`、`parseReturnStmt()`、`parsePrintfStmt()` 等函数。
  - `parseIfStmt()` 和 `parseWhileStmt()` 先解析条件，再递归调用 `parseStmt()` 解析分支或循环体，因此能够支持多层嵌套。`parseSwitchStmt()` 则重复调用 `parseCaseStmt()` 解析各个 case 和 default 分支。

- **表达式部分**中，`parseExp()` 和 `parseCond()` 分别从 `AddExp` 和 `LOrExp` 开始解析。每一级表达式函数先解析优先级更高的运算，再匹配本级运算符。
  - `parsePrimaryExp()` 解析括号表达式、左值和数值，`parseUnaryExp()` 进一步区分基本表达式、一元运算、函数调用和显式类型转换四种形式。
  - `parseMulExp()`、`parseAddExp()`、`parseRelExp()`、`parseEqExp()`、`parseLAndExp()` 和 `parseLOrExp()` 分层处理算术、比较和逻辑运算。对于文法中的左递归形式，将连续的运算符和操作数改用循环解析，例如 `parseAddExp()` 先解析一个 `MulExp`，再循环解析加减运算，因此 `a+b*c` 中乘法会优先结合。

在错误处理方面，`expect()` 检测缺少分号、右小括号和右中括号（i/j/k 类错误），按前一个已消费 Token 的行号报错，并补充缺失的 Token 以继续解析。语义分析结束后，若程序无错误，调用 AST 的 `output()` 按照课程组要求递归输出 Token 和文法标记，其中左递归表达式按归约顺序输出对应标记，最终生成 `parser.txt`。

### 3、语义分析部分

**整体思路**

`main.cpp` 在语法分析得到 AST 后，构造 `SemAnalyser`，初始符号表为 `nullptr`，调用 `analyze(*ast)` 从 `CompUnit` 根节点开始遍历语法树。遍历过程中，根据节点类型分派给各个 `visit` 函数，建立符号表和作用域，完成名字定义与使用、表达式类型、函数调用及语句合法性的检查。

**符号表与作用域**

- `midend/symbol.hpp/cpp` 定义 `Symbol` 和 `FuncSymbol`。`Symbol` 保存名字、定义行号、基本类型 `BType`（int/char/void）及是否为函数、常量、静态变量或数组等属性。通过 `makeSymbolType()` 根据这些属性得到符号表输出要求的具体类型，例如 `ConstIntArray`。`FuncSymbol` 在此基础上保存按顺序排列的形参符号，用于检查函数调用。
- `midend/symbolList.hpp/cpp` 中的 `SymbolList` 表示一个作用域，保存作用域编号 `scope_num` 和父作用域 `par_scope`。`symbolsMap` 用于按名字快速查找符号，`symbolsList` 用于按声明顺序输出符号表。
  - `addSymbol()` 通过 `findCurSymbol()` 检查当前作用域是否已有同名符号，检测 b 类重定义错误。
  - `findSymbol()` 从当前作用域开始逐层向父作用域查找，优先返回最近的定义，因此支持局部变量遮蔽外层同名变量。
- `midend/smeAnalyzer.hpp/cpp` 中的 `SemAnalyser` 通过 `cur_scope` 保存当前作用域，`allScopes` 保存按创建顺序排列的所有符号表。进入编译单元、函数或嵌套语句块时，由 `push_scope()` 创建新作用域并记录父作用域和编号；分析结束后调用 `pop_scope()` 回到父作用域。函数形参与函数体最外层的声明处于同一作用域，内部嵌套的 Block 则有独立的作用域。

**语义分析的核心函数**

- **遍历分派部分**由 `analyze()` 根据 `NodeType` 选择具体的分析函数，`analyzeChildren()` 按顺序遍历子节点。例如遇到 `CONST_DECL` 调用 `visitConstDecl()`，遇到 `STMT` 调用 `visitStmt()`。通过自顶向下遍历，在使用标识符时可以查找此前已经建立的符号表。
- **声明与函数部分**负责建立符号表。
  - `visitConstDecl()` 和 `visitVarDecl()` 从 AST 中提取声明的基本类型，以及 const、static、数组等信息，逐个构造 `Symbol` 并加入当前作用域。随后调用 `visitInitializer()` 分析数组长度及各个初始化表达式，其中数组长度必须为 int 类型。
  - `visitFuncDef()` 在外层作用域添加 `FuncSymbol`，进入函数作用域后由 `visitFuncFParam()` 建立形参符号表，同时将形参信息记录在函数符号中，再遍历函数体。`visitMainFuncDef()` 处理主函数作用域。使用 `returnType` 保存当前函数的返回类型，并通过 `hasReturn()` 检查有返回值的函数末尾是否存在 return 语句（g 类错误）。
- **语句部分**以 `visitStmt()` 为入口，根据首个子节点的类型或关键字分派到对应的语句分析函数。
  - `visitAssignStmt()` 调用 `checkWritableLVal()` 和 `visitExp()` 获取赋值两端的类型，检查常量赋值及左右类型匹配（h/e 类错误）。
  - `visitIfStmt()`、`visitWhileStmt()` 递归分析条件和语句体，`visitSwitchStmt()` 检查 switch 表达式与 case 常量的类型以及重复分支（e/n 类错误）。通过 `loopDepth` 和 `switchDepth` 记录嵌套层数，判断 break、continue 是否处于允许的语句环境（m 类错误）。
  - `visitReturnStmt()` 根据当前函数返回类型检查返回语句（e/f 类错误）；`visitPrintfStmt()` 解析格式字符串中的 `%d`、`%c`、`%s`，检查实参类型和数量（e/l 类错误）。
- **表达式部分**以 `visitExp()` 为统一入口。表达式分析函数返回 `ExprInfo`，包含基本类型、是否为数组和类型是否合法的信息，供外层表达式及语句的类型检查使用。
  - `visitLVal()` 根据标识符查找符号，检查名字是否定义、数组下标及使用方式是否合法（c/e 类错误）；`checkWritableLVal()` 在此基础上检查是否为常量。
  - `visitUnaryExp()` 处理基本表达式、一元运算、函数调用与显式类型转换，其中 `visitFuncCall()` 根据 `FuncSymbol` 检查用户函数的实参与形参数量及类型，并返回函数的返回值类型（c/d/e 类错误）。
  - `visitBinaryExp()` 依次分析二元运算的左、右操作数，检查数组参与运算及类型不匹配的问题。比较和逻辑运算产生 int 类型的结果，`isSameExpType()` 用于判断两个表达式的类型是否一致。

**语义分析的结果**

语义错误通过 `error.hpp` 中的全局 `Errors` 记录，`getNodeLine()` 可以递归获取语法节点中第一个 Token 的行号。若存在错误，`main.cpp` 按行号排序并输出 `error.txt`；否则调用 `SemAnalyser::output()`，按作用域编号和符号声明顺序生成 `symbol.txt`。同时通过 `getAllScopes()` 将已建立的符号表传给 `IRBuilder`，后续在 `Symbol` 中绑定对应的 LLVM IR `Value`，复用语义分析建立的名字与作用域信息。

### 4、中间代码部分

#### LLVM运行
```
llvm-link llvm_ir.txt libsysy.ll -S -o linked.ll
lli linked.ll
```
也可以把链接后的 IR 交给 Clang：
```
clang++ linked.ll -o program.exe
```
其中：
- `llvm_ir.txt` 是用户程序生成的 IR；
- `libsysy.ll` 提供 `get_int`、`put_int`、`put_char`、`put_string` 等运行时函数；
- `Module::toString()` 负责把全局变量、函数声明和函数指令序列输出成完整文本。

#### irBuilder的职责

**整体思路：复用整张 SymbolTable，并在 IRBuilder 遍历 AST 时重放语义分析创建的作用域。**

**`IRBuilder` 负责将语义分析通过的 AST 转换为 LLVM IR：**

- 它持有一个 `Module`，其中保存程序的全局变量和函数；函数内部再由 `BasicBlock` 保存指令序列。
- 生成过程中，`IRBuilder` 同时维护当前作用域、当前函数和当前基本块，并复用 `SemAnalyser` 已经建立的 `SymbolList`。
- 遍历 AST 时，它按照相同的作用域结构进入和退出符号表，通过符号查找变量、常量、函数及其类型信息；
- 创建对应的 `GlobalVariable`、参数或指令后，再将**生成的 IR `Value` （万物皆值）绑定回symbol**，供后续引用使用。

**`IR`生成逻辑以 `emit` 系列函数为核心：**

- `emitFunc` 生成函数和入口块，`emitBlock` 递归处理语句块，`emitDecl` 和 `emitDef` 生成变量、常量及数组，`emitStmt` 生成赋值、返回、分支和循环，`emitExp` 递归计算表达式并构造 LLVM 指令。
- 各层函数按照 AST 的父子关系自顶向下递归，最终将指令加入当前基本块，并由 `Module::toString()` 统一输出完整 LLVM IR。

#### llvm文件的职责

\llvm文件夹中，四个文件的职责大致是：
文件	保存的信息
type.hpp	**IR 中的类型**，例如 void、`i1`、`i8`、`i32`、指针、数组、函数类型
value.hpp	**所有可以作为操作数或结果的“值”**，例如常量、函数参数、全局变量、基本块、指令结果
instruction.hpp	**各类指令**，例如 add、`load`、`store`、`ret`、`br`、`call`
module.hpp	**整个程序的容器**，保存全局变量和函数，并提供遍历或打印接口

几个通用函数：

- `ref()` 返回一个 Value 在 LLVM IR 中的操作数表示：
  常量直接输出数值，全局变量使用 `@name`，局部指令结果使用 `%name`，基本块标签使用 `%label`
- toString是完整打印出整句赋值语句

### 中间代码实现

按课程组提供的2026版llvm教程

#### 第二章：主函数与常量表达式（完成）

- 要求实现：主函数、入口基本块、`return`，以及整数表达式。
- 现有实现：
    - `emitFunc()` 创建函数和入口基本块；`emitStmt()` 生成 `ret`。
    - `emitExp()` 已处理括号、一元正负号和二元 `+ - * / %`；整数取模生成 `srem`。
    - `evalConstExp()` 已支持整数括号、一元正负号和二元算术。全局初值在生成 IR 时直接求值；普通表达式可以先生成指令，之后再做常量折叠。

#### 第三章：全局变量与局部变量（完成）

- 要求实现：标量变量和常量的声明、初始化、读写与作用域查找。
- 现有实现：
    - `emitDecl()` 将 `VarDecl` 和 `ConstDecl` 交给 `emitDef()`；全局常量输出 `constant`，局部声明用 `alloca`，按需生成 `load` / `store`。
    - 嵌套 `Block` 已接通 scope 的进入与退出。沿用 `SemAnalyser::getAllScopes()`，由 `visibleSymbols` 跳过后面才声明的同名符号。

#### 第八章、第十一章（标量）：字符常量与显式强转。（完成）

- 要求实现：已有 `i8`、`ConstantChar`、`udiv/urem` 和 `zext` 输出。
- 现有实现：
  - 解码字符和转义，生成 `i8` 常量
  - `(char)i` 用 `trunc i32 ... to i8`，`(int)c` 用 `zext i8 ... to i32`
  - 编译期求值保留 `int/char` 的区别：char 运算后按 256 回绕，不做隐式整型提升。


#### **第四章：函数的定义及调用。**（完成）

- 要求：先用 `FuncSymbol` 的形参信息生成签名，进入函数 scope 后绑定标量形参；生成用户函数的 `call`，有返回值的调用返回 Value，`void` 调用不产生结果。无显式 `return` 的 `void` 函数在可达的函数末尾补 `ret void`。
- 然后接运行时声明和基本 I/O：先 `get_int/put_int`，再接 `printf`，先求值所有实参，再拆成 `put_*` 调用
- 验收：`int inc(int x){ return x+1; } int main(){ int n=get_int(); put_int(inc(n)); return 0; }`。输入 `4`，输出 `5`。

#### 一次小重构
- 目前的emitDef完全承担exp/数组/conststring从node到llvm节点到llvm ir指令生成的，非常复杂，可以把这三个分开
- 更好地构造llvm指令的方式，现在每一个指令都直接在emit里面写我觉得很不清晰，每个instruction可以在构造的地方用注释写出来文法，提供比较统一的makexxx"构造方式

#### 第七章、第十一章（数组）：一维数组和字符串初值。（完成）

- 要求：支持一维 int[] 和 char[] 的定义、初始化、下标访问及数组传参；再支持 char[] / const char[] 的字符串初始化，以及 printf 的 `%s` 输出。

- 数组定义：
  
  - `emitArrayDef()` 读取数组长度和初始化节点。全局 / static 数组通过`makeGlobal()` 保存为 `GlobalVariable`；
  
  - 普通局部数组通过`emitLocalAlloca()` 在函数入口分配空间,每个元素使用`makeGep()` 计算地址，再用 `makeStore()` 写入初值。
  
  - 字符串初值则先解码字节，再按数组长度补零或截断。
  
- 数组使用：

  - `emitLValAddress()` 统一计算左值地址。访问 `a[i]` 时，根据数组基址和下标生成 GEP；

  - `emitExp()` 对元素地址生成 `load`，赋值语句则生成`store`。

  - 裸数组名不读取元素，而是转换为首元素地址，用于数组传参或 `%s`输出。

- 数组传参：关键是区分“数组本体”和“数组首元素地址”对应的 GEP。

  调用者中的定长数组需要两级索引：

  ```llvm
  ; main：取数组首元素地址，再传给 set
  %first = getelementptr [3 x i32], [3 x i32]* %a, i32 0, i32 0
  call void @set(i32* %first)


#### 第五、六章：条件、短路和循环。（完成）

- if要求：先用 `icmp` 和 `br` 做 `if/else`，再令 `&&`、`||` 根据左边结果决定是否进入右边的块。
- while要求： 建条件块、循环体和出口；`continue` 回条件块，`break` 去出口。
- 第五章验收：定义 `int hit(){ put_int(9); return 1; }`，在 `main` 中执行 `if (1 || hit()) put_int(1);`，只输出 `1`，不会输出 `9`。
- 第六章验收：在 `main` 中执行 `int i=0; while(i<5){ i=i+1; if(i==2) continue; if(i==4) break; put_int(i); }`，输出 `13`。

**条件值cond的计算**

- emitcond：把cond的计算作为结果，单独取出
- emitAndExp emitOrExp：添加了短路逻辑，把下一个cond表达式和内层作为两个跳转block
- makeCondBr：直接判断需要跳转到哪里

**具体跳转命令的实现**

- 添加了icmp的cond参数，支持不同类型比较
- 添加了br命令的两种生成方式，支持有条件makeCondBr和无条件跳转makeBr

#### 第九章：switch语句（完成） 

- 第九章：接通 `case/default`、没有 `break` 时的贯穿
- `switch` 与循环嵌套时的跳转目标。验收：`switch(1){case 1: put_int(1); case 2: put_int(2); break; default: put_int(9);}`，输出 `12`。

**实现思路：**

- 第一遍：确定swtich筛选的变量，各个case条件和语句块构建，完成llvm的switch指令
- 第二遍：case内部语句的构建，每个case语句末尾的跳转（是break跳转到末尾，还是br自动贯穿到下一个块）


#### 第十章：静态局部变量（完成）
- 第十章：静态局部变量绑定到唯一命名的全局存储；初值只设一次，再次调用保留状态。验收：定义 `int next(){ static int n; n=n+1; return n; }`，在 `main` 中依次执行 `put_int(next()); put_int(next());`，输出 `12`。

实现思路：新增makeGlobal(globalName, globalType, initValues, isStatic, isConst)函数，在全局变量分支同时处理静态变量

#### 几处修复
1、针对中间代码测试库C，第14个测试点ObjectCodeCompilationError的问题
问题：在执行10000次while循环时，每次allocate变量会在函数结束时候才回收，导致栈溢出
fix：创建emitLocalAlloca函数，将alloca指令插入到当前函数的入口块中，在函数开始时，只分配一次空间

2、针对同一函数里，不同作用域的同名 static 会生成重复的 LLVM 全局定义
fix：不同作用域的同名 static 需要使用函数名、作用域编号和变量名共同构造唯一的 LLVM 全局名。

### 后端代码生成

#### 第一部分：基本框架

后端代码集中在 [code/backend/](code/backend/) 下。[codeGen.hpp](code/backend/codeGen.hpp) 声明 CodeGenerator 接口，[codeGen.cpp](code/backend/codeGen.cpp) 负责将 LLVM IR 翻译为 MIPS 指令，[mipsModule.hpp](code/backend/mipsModule.hpp) 负责保存和输出汇编。

- `generate()` 遍历 LLVM 模块里的全局对象和函数，返回 `MipsModule`。 
- `mipsGlobal()` 把一个全局对象翻译成 `.data` 中的一项。
- `mipsFunction()` 为当前函数建一个 `FrameLayout`，输出函数标签；遍历基本块，输出块标签、遍历指令。 
- `mipsInstruction()` 对 `inst.opcode` 做一次总分派。
- `mipsMemory()` 处理 `Load`、`Store` 和后续的 `Gep`。
- `mipsCompute()` 处理算术`Add/Sub/Mul`、比较、位运算和类型转换。
- `mipsControl()` 处理 `Br/Switch/Ret`。
- `mipsCall()` 处理 `Call`。在这里把 `get_int`、`put_int`、`put_char` 翻译为 `syscall`，之后补普通函数调用。 

[frameLayout.hpp](code/backend/frameLayout.hpp) 负责栈帧布局和 8 字节对齐。

- `FrameLayout(function)` 扫描指令对象，用 `nextOffset` 依次分配偏移量
- `objectOffset(inst)` 查 `alloca` 分配的局部对象在哪里
- `resultOffset(inst)` 查某条指令算出来的结果存在哪里
- `frameSize()` 查函数入口总共要申请多少字节 **（按8向上取整）**

#### 第二部分：整数标量、算术与基本 I/O
常量用 `li`，临时值从结果槽读，局部对象地址由 `$sp + 偏移` 得到，全局对象地址用 `la`。

mipsLoad逻辑：
la $t1, scale    # 取全局变量 scale 的地址
lw $t0, 0($t1)   # 从这个地址读出 7
sw $t0, 8($sp)   # 把 7 保存为 LLVM 临时值 %3

#### 第三部分：函数传参、跳转的实现
以调用sum（2，3）为例

1. mipsCall()：调用起点，在 main 里把 2、3 的参数存好
li  $t0, 2
sw  $t0, 0($sp)      # main 的第一个传参位置
li  $t0, 3
sw  $t0, 4($sp)      # main 的第二个传参位置
jal sum              # 跳到 sum，同时记录回来要接着执行的位置
nop
sw  $v0, 8($sp)      # 等 sum 返回后才执行：把 5 存下来
main 的栈帧已经留好了传参空间，只要 sw 写进 0($sp)，4($sp)即可

2. mipsFunction()：进入 `sum` 函数 ，保存$ra
sum:
    addi $sp, $sp, -24   # 给 sum 自己留 24 字节
    sw   $ra, 20($sp)    # 保存回到 main 的地址
20($sp)保存 $ra 回跳的位置，保证函数嵌套原来的返回地址也不会丢。

3. loadValue/mipsStore()：`sum` 把 2、3 读取到新的局部变量的栈上
lw    $t0, 24($sp)    # loadValue：读到 main 传来的 2
addiu $t1, $sp, 0     # mipsStore：算出局部变量 a 的地址
sw    $t0, 0($​t1)     # mipsStore：把 2 写进 a 的局部槽

main 写的是 0、4($sp)，为什么 sum 读的是 24、28($sp)？ 
因为进入 sum 把 $sp 降了 24 字节。用新的 $sp 加回 24，就找到了 main 原来写参数的地方。

4. Ret 分支：带着返回值回到 main
lw   $v0, 16($sp)     # 用 loadValue 取出 5，放进返回值寄存器
lw   $ra, 20($sp)     # 取回返回地址
addi $sp, $sp, 24     # 释放 sum 的栈帧，$sp 回到 main 的位置
jr   $ra              # 回到 main
nop
回到 main 后，就接上第 1 段的 sw $v0, 8($sp)。
参数从栈上传进去，结果从 $v0 带回来，`$ra` 指明回哪里。

#### 第四部分：字符标量和类型转换

1. 存取 char：变量用 lbu/sb，临时槽继续用 lw/sw
功能： char c = 'A'; 只写一个字节。以后读 c 时，用 lbu 把这个字节读成 0～255 的整数。

| [`FrameLayout`](code/backend/frameLayout.hpp) | `Alloca` 遇到 `Kind::Char` 就分配 1 字节。给 `int`、临时结果、`$ra` 分配 4 字节前，先把 `nextOffset` 向上对齐到 4 的倍数，整个栈帧仍按 8 字节对齐。 |
| [`mipsGlobal()`](code/backend/codeGen.cpp) | 全局 `char` 输出 `.byte`，和`.word`混排时输出 `.align 2`，保证字对齐。 |
| [`mipsLoad()` / `mipsStore()`](code/backend/codeGen.cpp) | 看 `inst.type.kind`：`Kind::Char` 用 `lbu/sb`，其他标量沿用 `lw/sw`。`mipsLoad()` 读完后，仍用 `storeResult(inst, "$t0", frame)` 写入临时槽。 |

2. 显式转换：用 andi 只留下有效位
函数实现：在 `mipsInstruction()` 加 Trunc 和 Zext 两个分支，转给同一个 mipsCast()

3. char 运算：结果一算出来就截断
函数实现： 在 `mipsCompute()` 里，加减乘复用现有指令。在最后的 storeResult() 前，判断 inst.type.kind == Kind::Char，是的话就追加 andi $t2, $t2, 255。
除法和取模：`Udiv` 生成 divu 后用 mflo 取商，`Urem` 生成 divu 后用 mfhi 取余

4. 读字符：`get_char`
功能： MARS 的 syscall 12 读取字符

#### 第五部分：数组和字符串接入

1. 局部数组：留出整段空间，Gep 算元素地址

**功能：** `int a[3]` 在栈上占连续的 12 字节，`a[1]` 的地址是 `a` 的起始地址加 4
`Gep` 计算这地址；后面的 `Store` 才把 `7` 写进去。

**函数实现：**
- [`FrameLayout` 的 `Alloca` 分支](code/backend/frameLayout.hpp#L44)：
`IntArray` 先对齐到 4 字节，再分配 `4 * arraySize`；`CharArray` 分配 `arraySize` 字节。
记一个 `objOffsets`，也就是整个数组的起点。
`Gep` 的结果是一个地址，现有 `default` 已经会给它分配 4 字节结果槽。
- [`loadAddress()`](code/backend/codeGen.cpp#L258)：保留全局地址的 `la`。
对局部指令，只有 `Alloca` 才用 `getObjOffset()` 加 `$sp`；
如果是 `Gep`，调用 `loadValue(address, reg, frame)`，用 `lw` 从结果槽取出地址。
- 在 [`mipsInstruction()`](code/backend/codeGen.cpp#L107) 加 `case Opcode::Gep`，转给新函数 `mipsGep()`。

现有的 [`makeGep()`]对定长数组生成 `[base, 0, index]`，对数组形参生成 `[base, index]`，
所以用 `.back()` 就能拿到真正的下标。


2. 全局数组：只换存放位置和取基址的方式
**功能 → MIPS：** `int a[3] = {2};` 放在 `.data`，访问时用 `la $t0, a` 取基址。

**函数实现：** 在 [`mipsGlobal()`](code/backend/codeGen.cpp#L31) 的标量分支前处理数组。
从 `global.initValues` 取 `ConstantInt` 的值，缺项按 `0`；
`IntArray` 用 `.align 2` 和 `.word`，`CharArray` 用 `.byte`。
中端已经把数组初值展开了，字符数组里的终止零也照原样输出。

**验收：** 把前一个例子的 `a` 移到全局，最后打印 `a[0]、a[1]、a[2]`，预期 `2 7 0`。

3. 数组传参：继续用第三阶段的栈槽，传一个地址

**功能：** 在 `main` 调用 `set(a)`。调用者把 `&a[0]` 放进第一个参数槽；`set` 取出这个地址，就是 `main` 原来的那个数组。
**MIPS → 函数实现：** 调用端仍是 `sw $t0, 0($sp)`、`jal set`。进 `set` 后，假设它的栈帧是 16 字节，就用 `lw $t0, 16($sp)` 取回这个地址。在 `loadAddress()` 里加一个 `Argument` 分支，并放在把对象转成 `Instruction` 之前

这里复用第三阶段的 `loadValue()`：它还是从 `frame.frameSize() + 4 * arg->index` 读取形参。

### 4. 字符串：把字符数组的首地址交给 MARS
**功能 → MIPS：** `char s[4] = "ab";` 的四个字节是 `97, 98, 0, 0`。
打印时，MARS 从 `$a0` 指向的位置读到第一个 `0` 为止；输入时，`$a0` 是缓冲区地址，`$a1` 是容量。

#### 第六部分：块标签和跳转指令
1. 基本块标签：先让每个跳转都有落点
功能： 中端会把 while 拆成条件块、循环体和退出块，mips.txt 里要有一个对应的标签。

函数实现： 在 `mipsFunction()`的基本块循环里，先输出 blockLabel(function.name, *block) + ":"，再翻译块里的指令。
`blockLabel()` 可以返回 "__label.." + functionName + "." + block.name。
mipsInstruction() 多传一个 function.name，后面 Br 和 Switch 也用这同一个函数生成目标标签

2. Icmp 算出真假，`Br` 根据真假跳转
功能： 用 int i = 0; while (i < 2) i = i + 1; 举例。
条件块里先有一条 icmp slt 算 i < 2，再有一条 br 读取结果：真就进循环体，假就退出。循环体末尾还有一条无条件 br，跳回条件块。

函数实现： 在 `mipsInstruction()`加两个分支：
- mipsIcmp()：和 mipsCompute() ，用 loadValue() 取两个操作数，根据 inst.cond 发比较指令，最后用 storeResult() 写回
- mipsBr()：`makeBr()` / `makeCondBr()`  已经把操作数顺序定好了。
只有一个操作数时，它是目标块，生成 j、`nop`；
三个操作数时是 [条件, 真目标, 假目标]，对第 0 项调用 loadValue()，第 1、2 项交给 blockLabel()。


3. Switch：逐个比较，命中就跳
功能： 依次匹配需要跳转的指令，遇到 break 还是继续执行下一个 case，由块末尾的普通 Br 决定。

函数实现： 新增 mipsSwitch()，对应 `makeSwitch()`  的操作数 [值, 默认块, case值, case块, ...]。
第 0 项用 loadValue() 取一次；
从第 2 项开始每次走两项，生成一组 beq 和 nop；
全部没命中，再跳第 1 项（default），中端也已经把第 1 项设成了 switch 的结束块。