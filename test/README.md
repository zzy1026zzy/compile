# 测试使用说明

## 1. 直接运行

在**项目根目录**打开 PowerShell。需要 CMake、C++17 编译器和 Python 3.10+，不需要安装 Python 第三方包。

```powershell
# 第一次运行，或改过C++代码：编译并测试
.\test\run_tests.ps1 -Stage L1 -Build
.\test\run_tests.ps1 -Stage L2 -Build

# 三个阶段一起测试
.\test\run_tests.ps1 -Stage All -Build

# 没改C++代码，只增加随机数量；Seed相同可复现
.\test\run_tests.ps1 -Stage L3 -Rounds 1000 -Seed 123
```

| 阶段 | 测试程序 | 检查内容 |
|---|---|---|
| L1 | `test/build/bin/LexerTest.exe` | Token、注释、转义、最长匹配、a 类错误 |
| L2 | `test/build/bin/ParserTest.exe` | 文法分支、优先级、输出顺序、i/j/k 错误恢复 |
| L3 | `test/build/bin/Compiler.exe` | 符号表、作用域、a～n 错误、类型及嵌套调用 |

三个程序共用 `code` 中的实现。L1/L2 使用独立测试入口，**不需要改 `main.cpp`**。构建产物在 `test/build`，不会覆盖 `code/build`。测试 CMake 为当前缺少直接头文件包含的 `tokenTable.cpp` 预包含了 `ostream`，未修改编译器源码。

其他参数：`-Rounds 0` 只跑固定样例；`-Keep` 保留通过样例；找不到 Python 时加 `-Python '你的python.exe完整路径'`。想测自己编译的程序，用 `-Stage L2 -Compiler '你的Parser.exe路径'`，它必须输出对应阶段的文件。

## 2. 加样例、看失败

在对应阶段的 `cases` 下放两个同名文件，运行时自动发现，不用改脚本：

| 文件 | 含义 |
|---|---|
| `demo.c` | 输入源程序，不是C++单元测试 |
| `demo.lexer.txt` | L1 正确程序的期望 Token 输出 |
| `demo.parser.txt` | L2 正确程序的期望语法输出 |
| `demo.symbol.txt` | L3 正确程序的期望符号表 |
| `demo.error.txt` | 错误程序的期望输出，例如 `2 i` |

每份 `.c` **只配一种**期望文件。使用 UTF-8，期望文件最后保留换行。答案按题目规则手写，不能把当前编译器的输出直接当正确答案。现成例子：`L1_lexer/cases/keyword_boundary.*`、`L2_parser/cases/minimal.*`。

失败时看终端的 `[FAIL]` 路径：

- `testfile.txt`：触发问题的程序。
- `failure.txt`：期望与实际的差异；超时通常要检查是否忘记消费 Token。
- 新文件测试还保存 `expected.*.txt`、实际输出、`stdout.txt`、`stderr.txt`。
- 汇总在各阶段 `.work/summary.txt`（原有对拍）和 `.work/extra_summary.json`（新增测试）。

退出码：`0` 全通过，`1` 测试失败，`2` 参数或环境有误。L1/L2 的 `.work` 下次运行会重建，重要失败样例及时复制到 `cases`。

## 3. 考试新增词法：以 `+=` 为例

1. **登记 Token**：在 `code/frontend/tokenTable.hpp` 的 `DELIMITER_TOKENS` 中加入 `+=` 对应类型。新增关键字则加到 `RESERVED_TOKENS`，类型名按试卷要求。
2. **完成识别**：在 `lexer.cpp` 的 `read_op_or_delim()` 先识别双字符 `+=`，再识别单字符 `+`，正确推进字符位置。新增关键字通常可以直接复用 `read_ident_or_key()` 的关键字表查询。
3. **加固定测试**：在 `test/L1_lexer/cases` 新建样例，分别测 `a+=1;`、`a += 1;`、`a+1;`；若加关键字 `do`，同时测 `do` 和 `doubleName`，防止截断标识符。
4. **同步测试规则**：更新 `L1_lexer/differential_test.py` 中的 `KEYWORDS` / `TWO_CHAR` / `ONE_CHAR`。若旧样例也会出现新 Token，同步 `L2_parser/differential_test.py` 的 `TOKEN_CODES`。
5. **重新构建运行**：`.\test\run_tests.ps1 -Stage L1 -Build`。

做到这一步只证明词法识别通过；`+=` 能否作为语句使用，还需要 Parser 支持。

## 4. 考试新增语法：以 `do Stmt while (Cond);` 为例

1. **先写产生式**，确定每个位置解析 `Stmt`、`Cond` 还是 `Exp`，以及试卷要求输出哪些语法成分。
2. **先完成词法**：为 `do` 加关键字 Token，跑 L1。
3. **在 `parser.cpp` 的 `parseStmt()` 加分支**：按 `do → parseStmt → while → ( → parseCond → ) → ;` 的顺序消费 Token、添加 AST 子节点。参照现有 `while` 分支，复用 `parseToken()` 的 i/j/k 恢复，别自己抛异常代替。
4. **检查判定辅助函数**：新增语句起始符时检查 `isStmtStart()`；新增表达式起始符时检查 `isExpStart()`；新增赋值形式检查 `isAssignStmt()`。否则可能进不了新分支或恢复后卡住。
5. **按需改 AST**：仍属于 `Stmt` 可复用现有节点；只有新增独立语法成分时，才补 `ast.hpp` 的节点类型/类和 `ast.cpp` 的名称输出。若拆出解析函数，在 `parser.hpp` 加声明。新增二元运算符还要确定优先级及归约输出位置。
6. **在 `test/L2_parser/cases` 加测试**：最简单语句、嵌套块、与 `if/while` 混用、缺少 `)`、缺少 `;`。正确样例配 `.parser.txt`，错误样例配 `.error.txt`，运行 `.\test\run_tests.ps1 -Stage L2 -Build`。

注意当前文法：`Exp → AddExp`，`Cond → LOrExp`；`(Exp)` 里的 `Exp` 不包含关系/逻辑运算，不能把 `!(x==2)` 当作当前文法的正确样例。新增文法的随机生成，需要继续修改 L2 的 `generated_cases()`；只加固定样例不会自动生成新语法。

L3 公共错误库入口：

```powershell
.\test\run_tests.ps1 -Stage L3 -PublicZip '.\tmp\2026语义分析作业公共测试程序库-错误程序库.zip'
```

不传路径时自动查找上述 ZIP，不存在会明确显示 `[SKIP]`。随机测试覆盖已实现的生成规则，不能保证任意新文法都正确。L3 当前发现的问题见 [L3_semantic/README.md](L3_semantic/README.md)。
