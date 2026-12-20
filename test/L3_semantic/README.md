# L3 语义测试

在项目根目录运行：

```powershell
.\test\run_tests.ps1 -Stage L3 -Build
.\test\run_tests.ps1 -Stage L3 -Rounds 1000 -Seed 123
```

- `cases`：35 份固定样例，覆盖 15 种符号类型、作用域编号、遮蔽、函数形参、语句分派和 a～n 错误。`d_initializer_nested`、`d_outer_still_checks_inner`、`ijk_recovery_semantic` 等对应聊天中排查过的问题。
- `random_cases.py`：每轮生成 1 份正确程序和 1 份错误程序。随机组合 int/char 表达式、类型转换、嵌套调用、声明、块、if/while/switch，生成器独立记录符号表；在明确行号注入 1～6 处错误，比较完整错误输出。默认 100 轮，即 200 份随机样例。
- 公共库 ZIP 可用 `-PublicZip <路径>` 指定，读取每个目录的 `testfile.txt` / `error.txt`。当前仓库未带该 ZIP，不计入已验证数量。

固定样例覆盖 a～n；随机错误注入目前覆盖 b/c/d/e/h/i/j/l/m/n，不代替固定样例。L2 正确程序检查 Token 序列、文法标记和指定归约次数；文件样例及课程示例额外比较完整输出。

**回归用例：`cases/e_unary_array.c`。** `-a` 中 `a` 是数组，正确输出为 `3 e`。原先的一元表达式分析函数（现为 `visitUnaryExp()`）对 `UNARY_OP` 直接调用 `node2token()` 导致报错行号为 -1，现已改用 `getNodeLine()` 并通过该用例。

新增样例放 `.c` 和同名 `.symbol.txt` / `.error.txt`，参考 [总说明](../README.md)。失败源程序和差异保存在 `.work` 中。
