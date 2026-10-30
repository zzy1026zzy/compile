# 编译器使用说明

## 1、运行指令

解压后，输入放在 `./testfile.txt`

```powershell
cmake -B build -S . -G Ninja
cmake --build build
& '.\build\Compiler.exe'
```

`main.cpp` 后半部分用注释标出了本阶段的输出：

- 词法分析输出：`lexer.txt`
- 语法分析输出：`parser.txt`
- 错误输出：发现已处理错误时写入 `error.txt`。

应该考虑在D盘（推荐）或者桌面下新建一个无中文文件夹并在其中打开项目进行开发，推荐使用编辑器为CLion（cpp/c），cpp项目需要理解cmake运行原理。

### Clion

机房CLion可能会选定一个3.15.3版本的cmake，需要按照以下步骤进行操作：

点击File->Settings->Build,Execution,Deployment->Toolchains->MinGW

将Environment选择为C:\mingw64

CMake设为C:\Program Files\CMake\bin\cmake.exe

Debugger选择为MinGW-w64文件都在**运行命令时所在目录。

### vscode

**让终端找到编译工具**

```
# 临时配置当前终端，不修改系统环境
$env:Path = "C:\mingw64\bin;C:\Program Files\CMake\bin;" + $env:Path

# 检查三个工具能否找到
g++ --version
cmake --version
ninja --version
```

如果只有 `ninja` 找不到，把 **`ninja.exe` 所在的文件夹**也加入：

```
$env:Path = "实际的Ninja文件夹路径;" + $env:Path
```

## 2、添加词法：以 `+=` 为例

**第一步：打开 `frontend/tokenTable.hpp`，登记 Token。**

在 `DELIMITER_TOKENS` 宏中添加 `X(PLUSASSIGN, "+=")`，注意宏各行末尾的续行反斜杠。

**第二步：打开 `frontend/lexer.cpp`，修改 `read_op_or_delim()`。**

参照已有 `<=` 的处理：当前字符是 `+`、下一字符是 `=` 时，构造完整的 `+=`，一共消费两个字符；单独的 `+` 仍走原逻辑。

如果加的是关键字，例如 `do`，则在 `tokenTable.hpp` 的 `RESERVED_TOKENS` 添加 `X(DOTK, "do")`，现有 `read_ident_or_key()` 会查表。

其他词法变化按入口找：数字改 `read_number()`，字符改 `read_char()`，字符串改 `read_string()`；新增一类识别入口时才改 `scan_token()` 的分发，并在 `lexer.hpp` 声明新函数。

**第三步：在 `testfile.txt` 写完整程序，放入最小语句编译运行。**

例如：

```c
int main(){
    int a=0;
    a+=1; a + 1;
    return 0;
}
```

看 `lexer.txt`：第一段应识别出 `PLUSASSIGN +=`，第二段仍应是 `PLUS +`。再试 `a += 1;`。

若加关键字 `do`，再试 `do` 和 `done`，后者应保持为标识符。

## 3、添加语法：以 `do...while` 为例

目标产生式：`Stmt → 'do' Stmt 'while' '(' Cond ')' ';'`。

**第一步：先完成 `do` 的词法识别。**

在 `tokenTable.hpp` 添加 `DOTK`，开启词法输出确认 Token 正确。

**第二步：打开 `frontend/parser.cpp`，在 `parseStmt()` 加分支。**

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

关键字、标点交给 `parseToken()`；语句体交给 `parseStmt()`；条件交给 `parseCond()`。

**第三步：仍在 `parser.cpp`，检查起始符判断。**

在 `isStmtStart()` 加上 `DOTK`。如果新增的是表达式起始形式，检查 `isExpStart()`；新增赋值形式，则检查 `isAssignStmt()` 和 `parseStmt()` 的赋值分支。

**第四步：按需补声明和 AST，现有节点能用就不新增。**

这个例子仍属于 `Stmt`，可以直接复用现有节点。如果拆出新的解析函数，在 `parser.hpp` 加声明；只有题目新增独立语法成分时，才在 `ast.hpp` 增加节点，并在 `ast.cpp` 补对应名称输出。新增二元运算符要按优先级放入 `parseMulExp()`、`parseAddExp()` 等对应函数。

**第五步：用完整程序验证。**

在 `tmp/testfile.txt` 写：

```c
int main(){
    int x=0;
    do x=x+1; while(x<3);
    return 0;
}
```

编译运行，先看 `parser.txt` 中 Token 顺序和 `<Stmt>` 输出。再把语句体换成 `{...}`，测试嵌套；最后分别删除 `)`、`;`，检查 `error.txt` 的 j/i 错误和行号。
