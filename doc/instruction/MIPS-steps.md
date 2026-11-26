# MIPS 后端：分步实现与验收

按 [MIPS-2026 指导书](doc/instruction/MIPS-2026.md) 阅读。下面分 **6 次提交**：每次只补本节功能，用给出的程序验收后再进入下一节。前一节的用例可以继续用于回归。

**当前起点**：[MipsModule](code/backend/ir/mipsModule.hpp) 已经能拼出 `.data` 和 `.text`，[CodeGenerator](code/backend/codeGen/codeGen.cpp) 已经开始遍历全局变量、函数和指令，[FrameLayout](code/backend/codeGen/frameLayout.hpp) 已经区分局部对象与指令结果，并按 8 字节对齐。沿用这三个模块。第一版把临时结果放在固定栈槽里，使用少量 `$t` 寄存器计算，暂缓 `phi`、寄存器分配和优化 pass。

**每次怎么测**：把本节用例放入运行目录的 `testfile.txt`，运行编译器生成 `mips.txt`，再用课程版 `mars-2026-BUAA.jar` 汇编运行。需要输入时，把输入交给 MARS 中运行的程序。遇到输出不对，先对照 `llvm_ir.txt`，再找对应的汇编。可以在生成的汇编里用 `#` 标出对应的 IR 指令。

## 第 1 次：接通整体框架与 `main` 退出

**读指导书：** 第一节「MIPS 快速回顾」，先看 `.data`、`.text` 和寄存器用途。

- [main.cpp](../../code/main.cpp) 调用 `generate()` 并写 `mips.txt`，包含 `codeGen.hpp`；[CMakeLists.txt](../../code/CMakeLists.txt) 负责单独编译 `backend/codeGen/codeGen.cpp`。
- 这一阶段只需生成 `main` 标签，并将 `Ret` 翻译为 syscall 10。

**验收（已通过）：** 将 `int main() { return 0; }` 放入 `testfile.txt`，确认生成的 `mips.txt` 内容如下：

```asm
.data
.text
main:
    li $v0, 10
    syscall
```

**提交建议：** `feat: 接通 MIPS 后端与 main 退出`

## 第 2 次：整数标量、算术与基本 I/O

**读指导书：** 第二节「`.data` 段生成」先看标量；第三节（1）（2）只看栈帧和固定栈槽的做法。

- 先修现有 `Load` 和 `Store`：`Load` 的地址是 `operands[0]`，加载后结果存入 **Load 自己的结果槽**；`Store` 的值和地址分别是 `operands[0]`、`operands[1]`。`getObjOffset()` 只能查 `Alloca` 对象。`Alloca` 本身在布局时已经分好空间，翻译时不用再次调整 `$sp`。
- 在 `codeGen.cpp` 集中实现 `loadValue`、`loadAddress`、`storeResult`：常量用 `li`，临时值从结果槽读，局部对象地址由 `$sp + 偏移` 得到，全局对象地址用 `la`。沿用现有 `.word` 输出整数全局标量。再按“取两个操作数 → 计算 → 写回结果”补齐加减乘除模；有符号的整数除法和取模分别取商与余数。
- 在已有 `mipsCall` 声明上接通 `get_int`（5）、`put_int`（1）、`put_char`（11）。`printf` 在中端已经拆成这些调用，格式串里的空格和换行也会走 `put_char`。这里先支持输出传入的字符常量，完整的 `char` 存取留到第 4 次。

**验收：** 输入 `4`，输出 `14 -4 -2`。

```c
const int bias = 2;
int scale = 3;

int main() {
    int x = get_int();
    int y = x * scale + bias;
    printf("%d %d %d\n", y, (0 - y) / 3, (0 - y) % 3);
    return 0;
}
```

**提交建议：** `feat: 支持 MIPS 整数标量、算术与基本输入输出`

## 第 3 次：普通函数调用、传参与返回

**读指导书：** 第三节（4）「函数调用」。先定好一套本编译器自己的约定，调用双方使用同样的偏移。

- 扩展 `FrameLayout`：本函数栈帧低地址处预留传出参数区，再放局部对象、临时结果和 `$ra` 保存槽。预留大小按本函数所有普通调用中的最多参数数计算。首版参数全部走栈：调用者把第 `i` 个参数写到 `4*i($sp)`，被调用者建帧后从 `frameSize + 4*i($sp)` 读取（`i` 从 0 开始）。按 `Argument::index` 认参数；当前中端会复制 `Argument` 对象。
- `Call` 操作数第 0 项是被调函数，后面才是实参。普通调用用 `jal`，非 `void` 结果从 `$v0` 写回结果槽。普通 `Ret` 先把返回值放入 `$v0`，再恢复 `$ra` 和 `$sp`，用 `jr $ra` 返回；`ret void` 不取返回值。先给普通函数统一保存 `$ra`，叶函数省略保存可以以后做。

**验收：** 无输入，输出 `17 18`。一个例子同时验证 5 个参数、嵌套调用和静态局部状态。`static n` 已由中端变成全局对象，复用第 2 次的 `.word` 路径。

```c
int inc(int x) { return x + 1; }

int sum5(int a, int b, int c, int d, int e) {
    static int n;
    n = n + 1;
    return inc(a) + b + c + d + e + n;
}

int main() {
    printf("%d %d\n", sum5(1, 2, 3, 4, 5), sum5(1, 2, 3, 4, 5));
    return 0;
}
```

**提交建议：** `feat: 支持 MIPS 用户函数调用与返回`

## 第 4 次：字符标量和类型转换

**读指导书：** 第二节看 `.byte`，第三节（1）看字节大小和对齐；转换语义对照 [LLVM 阶段的 README](README.md#指导书对照)。

- `char` 对象占 1 字节，用 `lbu/sb` 访问；`int` 对象、指针值和临时槽仍按 4 字节对齐。全局 `char` 用 `.byte`。参数槽仍是 4 字节，形参对应的 `char` 局部对象按 1 字节写入。
- `Trunc` 到 `i8` 时保留低 8 位；`Zext` 按源类型取有效位，`i8` 保留 8 位、`i1` 保留 1 位。`char` 加减乘的结果按 256 回绕，写回 **临时结果槽前** 就要截断，因为结果可能直接被后续指令使用。`Udiv/Urem` 用无符号除法。接通 `get_char`（12），将结果归一为低 8 位。

**验收：** 输入 `Z`，输出 `Z 250 4 125`。这里 `(char)506` 得到 250，字符运算 `250 + 10` 回绕为 4。

```c
int main() {
    char key = get_char();
    int n = 506;
    char c = (char)n;
    char d = c + (char)10;
    char q = c / (char)2;
    printf("%c %d %d %d\n", key, (int)c, (int)d, (int)q);
    return 0;
}
```

**提交建议：** `feat: 支持 MIPS 字符与显式类型转换`

## 第 5 次：数组、数组传参和字符串

**读指导书：** 第二节「`.data` 段生成」和第三节（3）「数组操作」。

- `Alloca` 按数组长度分配连续空间：`int[N]` 为 `4*N` 字节，`char[N]` 为 `N` 字节。全局数组按 `initValues` 输出完整初值，缺项补零；字符数组可以直接输出 `.byte`，保留 IR 已经生成的终止零。
- 实现 `Gep`：定长数组的操作数是 `[base, 0, index]`，数组形参是 `[base, index]`。两种情况都算 `base + index × 元素大小`，将地址存到结果槽。`Load/Store` 再通过这个地址访存。局部数组的基址来自栈，全局数组用 `la`，数组形参从参数槽取出基址。
- `put_string`（4）把字符串地址放进 `$a0`；`get_string`（8）把缓冲区地址和容量分别放进 `$a0`、`$a1`。用课程版 MARS 验证末尾的换行和 `\0`，容量以字节计。

**验收：** 输入一行 `xy`，预期两行输出：`7 0 ab 0` 和 `xy`。第一处输出同时检验全局数组补零、局部字符数组和数组传参；最后一行的换行由 `get_string` 保留在缓冲区内。

```c
int a[3] = {2};

void set(int a[]) { a[1] = 7; }

int main() {
    char s[4] = "ab";
    set(a);
    printf("%d %d %s %d\n", a[1], a[2], s, (int)s[3]);
    get_string(s, 4);
    printf("%s", s);
    return 0;
}
```

**提交建议：** `feat: 支持 MIPS 数组寻址与字符串输入输出`

## 第 6 次：分支、循环与 `switch`

**读指导书：** 第三节开头看 `.text` 标签，第四节「可能的改进」看标签命名；对照 [LLVM 阶段 README](README.md#指导书对照) 的条件、循环和 `switch`。

- 给 `mipsFunction()` 补上基本块标签。入口块和其他块都要能被跳转；标签需要包含函数身份，并和函数、全局数据标签区分开。当前的 `entry` 和块编号会在不同函数里重复。
- `Icmp` 输出 `0/1` 到结果槽，按 `inst.cond` 区分有符号与无符号比较；补齐现有 `And/Or`。`Br` 只有一个操作数时直接跳；有三个时按 `[条件, 真目标, 假目标]` 发出跳转。`Switch` 按 `[值, 默认块, case 值, case 块, ...]` 逐项比较，全部未命中就跳默认块。
- 中端已经表达了短路、`break/continue` 和 case 贯穿，后端照 IR 的目标块生成跳转即可。实现时先跑通 `Icmp + Br`，再加 `Switch`。

**验收：** 无输入，只输出 `15`。循环累加 `1 + 3`，短路跳过 `hit()`，随后从 `case 4` 贯穿到 `case 5`。

```c
int hit() { printf("bad\n"); return 1; }

int main() {
    int i = 0;
    int s = 0;
    while (i < 4) {
        i = i + 1;
        if (i == 2) continue;
        if (i == 4) break;
        if (1 || hit()) s = s + i;
    }
    switch (s) {
        case 4: s = s + 10;
        case 5: s = s + 1; break;
        default: s = 0;
    }
    printf("%d\n", s);
    return 0;
}
```

**提交建议：** `feat: 支持 MIPS 分支、循环和 switch`

## L4 收尾：验收基础版本，预留优化入口

跑一遍以上用例和 [L4 综合样例](doc/question/L4-代码生成1.md)，用同样的输入对照 LLVM 版和 MARS 版的输出，再用一个较大的局部数组和一个长循环检查栈偏移与性能。大栈帧如果超出指令的立即数范围，用寄存器计算栈地址和调整量。保持编译器只读 `testfile.txt`、产生 `mips.txt`；错误程序仍走 `error.txt`。保留 `Module::toString()` 作为 IR 输出接口，在驱动中为 `IRBuilder → MIPS 后端` 之间留一个默认关闭的优化开关。优化算法放到下一次作业。
