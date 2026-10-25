# L2 语法分析回归测试

在仓库根目录运行：

```powershell
.\test\run_tests.ps1 -Stage L2 -Build
```

默认使用 `test/build/bin/ParserTest.exe`。也可以指定编译器路径或调整单个样例超时：

```powershell
python test/L2_parser/differential_test.py --compiler test/build/bin/ParserTest.exe --timeout 5 --keep
```

默认在固定覆盖样例之外，再生成 100 个确定性的合法程序，以及 100 个从合法程序随机删除 `)` 或 `]` 的错误输入。错误输入检查 Parser 能否正常返回并写出错误文件；缺少分号的测试由固定用例覆盖。增大数量或复现某个随机批次：

```powershell
python test/L2_parser/differential_test.py --rounds 500 --mutations 500 --seed 123
```

运行 2026 公共测试程序库中的全部样例：

```powershell
python test/L2_parser/public_library_test.py
```

评测器会在独立目录中运行每个输入。课程正确样例的 `parser.txt` 会与题目文档中的样例输出逐行比较；其他正确程序会核对 Token 序列、指定文法标记、重复表达式归约次数及输出结尾。错误用例检查缺少分号 `i`、右小括号 `j`、右中括号 `k`，以及课程错误样例中的词法错误和按行排序。Token 期望序列复用 `test/L1_lexer/differential_test.py` 中的词法 oracle。超时用于捕获 Parser 未消费 Token 导致的死循环。

失败样例保留在 `test/L2_parser/.work/case_*/`，其中有输入、编译器输出和 `failure.txt`；汇总写入 `.work/summary.txt`。通过的样例默认删除，传入 `--keep` 可保留全部样例目录。

固定用例按文法产生式组织，覆盖常量/变量声明及标量、数组、列表初值，`static` 和多定义；三种函数返回类型、空/多形参和数组形参、空/多实参；块项声明/语句；赋值、表达式、嵌套块、`if/else`、`while`、`switch` 的 `case/default`、`break/continue`、有/无返回值、`printf` 和空语句；括号表达式、标量/数组左值、整数/字符常量、函数调用各形式、类型转换和一元运算；各级算术、关系、相等和逻辑运算，以及 i/j/k 错误恢复。随机用例组合局部/全局变量、数组、函数调用、赋值、表达式、条件、循环、块和输出语句。

评测器会对每个正确用例核对 Token 序列、该用例指定的语法成分标记、禁止输出的节点名和 `<CompUnit>` 收尾。它不是完整的独立语法 oracle，新增文法分支时应同步添加覆盖用例；输出错误会保留完整现场供定位。
