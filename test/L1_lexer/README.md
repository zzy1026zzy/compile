# L1 词法分析对拍器

## 运行

在仓库根目录执行：

```powershell
.\test\run_tests.ps1 -Stage L1 -Build
```

默认使用：

```text
test/build/bin/LexerTest.exe
```

也可以手动指定可执行文件：

```powershell
python test/L1_lexer/differential_test.py --compiler test/build/bin/LexerTest.exe
```

默认包含 6 个固定用例和 100 个确定性随机用例。修改随机测试规模：

```powershell
python test/L1_lexer/differential_test.py --rounds 500 --seed 123
```

## 输出和失败样例

脚本会为每个样例创建独立运行目录，向其中写入 `testfile.txt`，再启动编译器。
正确样例比较 `lexer.txt`，错误样例比较 `error.txt`。失败样例会保留在：

```text
test/L1_lexer/.work/case_xxxx/
```

其中包含：

- `testfile.txt`：实际输入；
- `lexer.txt`：正确程序的编译器实际输出；
- `error.txt`：错误程序的编译器实际输出；
- `failure.txt`：期望输出、实际输出和首个差异；
- `summary.txt`：整个批次的失败摘要。

## 对拍规则

脚本内置的 oracle 只覆盖 L1 要求的词法规则：

- 标识符和关键字；
- 整数、字符、字符串常量；
- 空白和单行/多行注释；
- 单字符和双字符运算符；
- 单独出现的 `&`、`|` 报告 `a` 类错误。

它不检查语法和语义，因此测试输入可以是词法片段，不一定是完整 SysY 程序。
