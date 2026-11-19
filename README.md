# 编译器使用说明

## 1、运行指令

解压后，输入放在 `./testfile.txt`

```powershell
cd code
cmake -B build -S . -G Ninja
cmake --build build
& '.\build\Compiler.exe'
```

本地请使用上述 **MSVC x64 (Ninja)** 终端，它会自动加载 MSVC 环境，无需手动使用 `--preset`；F5 / Ctrl+F5 的用法保持不变。

`main.cpp` 后半部分用注释标出了本阶段的输出：

- 词法分析输出：`lexer.txt`
- 语法分析输出：`parser.txt`
- 语义分析输出：`symbol.txt`
- 错误输出：发现已处理错误时写入 `error.txt`。

### 中间代码生成

#### llvm文件的职责

四个文件的职责大致是：
文件	保存的信息
type.hpp	IR 中的类型，例如 void、`i1`、`i8`、`i32`、指针、数组、函数类型
value.hpp	所有可以作为操作数或结果的“值”，例如常量、函数参数、全局变量、基本块、指令结果
instruction.hpp	各类指令，例如 add、`load`、`store`、`ret`、`br`、`call`
module.hpp	整个程序的容器，保存全局变量和函数，并提供遍历或打印接口

几个通用函数：ref用于引用相关value的寄存器，toString是完整打印出整句赋值语句


#### 符号表的关系

参考项目不是用 AST 节点 → Symbol 映射，而是复用整张 SymbolTable，并在 IRBuilder 遍历 AST 时重放语义分析创建的作用域。
1. SymbolBuilder 建符号表。 它遍历 AST，创建函数、变量、参数的 Symbol，并把它们放入当前作用域。遇到退出作用域时，符号表会保留该作用域，供后续重放；`main` 则通过 insert_main() 加入符号表。
2. IrBuilder 再遍历 AST，按当前作用域查符号。 例如生成普通函数时，它从函数定义的 AST 里读出名字，用 symbol_table.get(name) 取 FuncSymbol，再从符号读取返回类型和参数。进入函数体或嵌套块时调用 replay_enter_scope()，离开时调用 replay_exit_scope()，让同名变量能按正确作用域查到。
3. 生成的 IR 值绑回符号。 创建函数、变量或参数的 IR 对象后，参考项目调用 symbol->set_ir_value(...)；之后遇到变量引用或函数调用，再从符号取回对应的 IR 值。

### 指导书对照

按 `doc/instruction/LLVM-2026.md` 阅读。

#### 第二章：主函数与常量表达式

- 要求实现：创建主函数和基本块，生成 return；处理数字、括号、一元正负号，以及 `+ - * / %`。
- 现有实现：
    - `emitFunc()` 创建 Function 和入口 BasicBlock。
    - `emitBlock()` 遍历语句；`emitStmt()` 生成 return。
    - `emitExp()` 返回表达式的 Value，运算指令依次放入 `curBlock`。整数和二元 `+ - * /` 已接通。
    - 一元正负号在 `UNARY_EXP` 中处理；取模增加 `srem` 指令。
    - `evalConstExp()` 已支持括号和二元 `+ - * / %`，还要补一元正负号。

例如指导书第二章“常量表达式”中的 `1+2+3*4`。放入 `int main(){ 1+2+3*4; return 0; }`，按当前不做常量折叠的方式生成：

```llvm
define i32 @main() {
entry:
  %0 = add i32 1, 2
  %1 = mul i32 3, 4
  %2 = add i32 %0, %1
  ret i32 0
}
```

- `emitExp()` 先递归得到操作数：`1`、`2` 是 ConstantInt，`1+2` 生成第一条 add，返回该指令作为 Value。
- 接着生成 `3*4`，再把前两条指令的结果作为最后一条 add 的操作数，三条指令依次存入 `curBlock->instructions`。
- 这是表达式语句，算出的 15 不再使用；`emitStmt()` 最后追加 `ret i32 0`。如果同一表达式用于全局初值，例如 `int a=1+2+3*4;`，则由 `evalConstExp()` 直接算出 15，输出 `@a = global i32 15`。

#### 第三章：全局变量与局部变量

- 要求实现：全局变量及常量、局部变量及常量的声明和初始化；变量读取、赋值；按作用域找到正确的变量。
- 现有实现：
    - `build()` 先处理全局声明，再处理函数。
    - 全局变量用 `evalConstExp()` 算初值，保存为 GlobalVariable。
    - 局部变量生成 alloca；初始化和赋值生成 store，读取生成 load。
    - 创建存储后，通过 `symbol->setIRValue()` 把地址绑回符号。
    - `emitDecl()` 接入 ConstDecl，公用emitDef。
    - 嵌套 Block 进入对应 scope、处理内容、再退出。
    - 符号表的用法
      - 直接复用 `SemAnalyser::getAllScopes()`，不用重新生成语义符号表。
      - 声明时从当前 scope 取 Symbol 并绑定地址；使用时查 Symbol，再取 `getIRValue()`。
      - 完整 scope 已保存后面才声明的变量，需要记录当前已遇到的声明，查找时跳过尚未声明的同名符号。例如 `int a=1; int main(){ int x=a; int a=2; return 0; }` 中，x 应读取全局 a。

#### 第八章、第十一章：char 与显式类型转换

- 要求实现：char 使用无符号 `i8`，算术结果仍为 char；int 与 char 混用必须显式强转。
- 现有实现：
    - 已有 `Kind::Char`、ConstantChar 和 i8 的分配、读取框架。
    - `NUMBER` 仍统一调用 `stoi()`，强转也未生成指令，尚未完整支持 char。
- 还需补充：
    - 识别字符常量并解码转义。
    - char 运算保留低 8 位，除法和取模用 `udiv/urem`。
    - `(int)c` 生成 `zext i8 ... to i32`；`(char)i` 生成 `trunc i32 ... to i8`。
    - `evalConstExp()` 同步支持字符和强转，例如 `(char)300` 得到 44。
- 教程注意：
    - 转换表的 `trunc ... to i32` 应为 `to i8`。
    - 按今年文法，`char a = 255` 应写为 `char a = (char)255`，`c + 1` 应写为 `c + (char)1`。

#### 后续章节

- 第四章：补函数形参、调用和输入输出。
- 第五、六章：补条件判断、短路、循环和 break/continue。
- 第七章：补一维数组、元素地址计算和数组传参；Type 需要保存元素类型和长度。
- 第九、十、十一章：补 switch、静态局部变量和字符串初始化。静态局部变量使用唯一命名的全局存储，只初始化一次。

先补第二、三章的缺项，再接通 char 和强转，之后继续第四章。