# 编译器使用说明

## 1、运行指令

在项目根目录 `compile` 打开 PowerShell。源程序放在根目录的 `testfile.txt`，保存为 UTF-8。

```powershell
cmake -S code -B code/build
cmake --build code/build
& '.\code\build\Compiler.exe'
```

如果当前在 code 目录，改为：
```powershell
cmake -S . -B build
cmake --build build
& '.\build\Compiler.exe'
```

`main.cpp` 后半部分用注释标出了四种输出，按需注释或取消注释对应代码：

- 词法分析输出：`lexer.txt`
- 语法分析输出：`parser.txt`
- 语义分析输出：`symbol.txt`
- 错误输出：发现已处理的错误时写入 `error.txt`。

文件都在**运行命令时所在目录**。当前仍执行原来的词法、语法、语义流程，输入需要是完整程序

只做词法分析时，还需手动注释 Parser 构建、语义分析调用及依赖它们的输出。

## 2、添加词法：以 `+=` 为例

**第一步：打开 `code/frontend/tokenTable.hpp`，登记 Token。**

在 `DELIMITER_TOKENS` 宏中添加 `X(PLUSASSIGN, "+=")`，Token 名按题目要求。注意宏各行末尾的续行反斜杠。

**第二步：打开 `code/frontend/lexer.cpp`，修改 `read_op_or_delim()`。**

参照已有 `<=` 的处理：当前字符是 `+`、下一字符是 `=` 时，构造完整的 `+=`，一共消费两个字符；单独的 `+` 仍走原逻辑。不要提前把 `+` 返回，也不要重复推进字符位置。

如果加的是关键字，例如 `do`，则在 `tokenTable.hpp` 的 `RESERVED_TOKENS` 添加 `X(DOTK, "do")`；现有 `read_ident_or_key()` 会查表，通常不用改函数。

其他词法变化按入口找：数字改 `read_number()`，字符改 `read_char()`，字符串改 `read_string()`；新增一类识别入口时才改 `scan_token()` 的分发，并在 `lexer.hpp` 声明新函数。

**第三步：在根目录 `testfile.txt` 写完整程序，在函数体中放入最小语句，开启词法输出，编译运行。**

新符号还未得到 Parser 支持时，先按第一节说明手动关闭后续分析，再单独查看词法输出。

在根目录 `testfile.txt` 写：

```c
int main(){
    int a=0;
    a+=1; a + 1;
    return 0;
}
```

看 `lexer.txt`：第一段应识别出 `PLUSASSIGN +=`，第二段仍应是 `PLUS +`。再试 `a += 1;`，确认空格不影响识别。若加关键字 `do`，再试 `do` 和 `done`，后者应保持为标识符。

## 3、添加语法：以 `do...while` 为例

目标产生式：`Stmt → 'do' Stmt 'while' '(' Cond ')' ';'`。

**第一步：先完成 `do` 的词法识别。**

按上一节在 `tokenTable.hpp` 添加 `DOTK`，开启词法输出确认 Token 正确，再处理语法。

**第二步：打开 `code/frontend/parser.cpp`，在 `parseStmt()` 加分支。**

参照现有 `while` 分支，遇到 `DOTK` 时按下面的顺序解析，每次把返回值用 `node->addChild(...)` 加入当前节点：

```text
parseToken(DOTK)
parseStmt()
parseToken(WHILETK)
parseToken(LPARENT)
parseCond()
parseToken(RPARENT)
parseToken(SEMICN)
```

关键字、标点交给 `parseToken()`；语句体交给 `parseStmt()`；条件交给 `parseCond()`。缺右括号、分号的 j/i 错误会沿用 `expect()` 的现有处理。

**第三步：仍在 `parser.cpp`，检查起始符判断。**

在 `isStmtStart()` 加上 `DOTK`。如果新增的是表达式起始形式，检查 `isExpStart()`；新增赋值形式，则检查 `isAssignStmt()` 和 `parseStmt()` 的赋值分支。

**第四步：按需补声明和 AST，现有节点能用就不新增。**

这个例子仍属于 `Stmt`，可以直接复用现有节点。如果拆出新的解析函数，在 `parser.hpp` 加声明；只有题目新增独立语法成分时，才在 `ast.hpp` 增加节点，并在 `ast.cpp` 补对应名称输出。新增二元运算符要按优先级放入 `parseMulExp()`、`parseAddExp()` 等对应函数。

**第五步：开启语法输出，用完整程序验证。**

在根目录 `testfile.txt` 写：

```c
int main(){
    int x=0;
    do x=x+1; while(x<3);
    return 0;
}
```

编译运行，先看 `parser.txt` 中 Token 顺序和 `<Stmt>` 输出。再把语句体换成 `{...}`，测试嵌套；最后分别删除 `)`、`;`，检查 `error.txt` 的 j/i 错误和行号。

条件用 `parseCond()`，普通表达式用 `parseExp()`，不要混用。程序卡住时先检查新增分支有没有消费 Token；输出顺序不对时检查 `addChild()` 顺序。
