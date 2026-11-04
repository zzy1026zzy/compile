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
- 语义分析输出：`symbol.txt`
- 错误输出：发现已处理错误时写入 `error.txt`。

### 中间代码生成

四个文件的职责大致是：
文件	保存的信息
type.hpp	IR 中的类型，例如 void、`i1`、`i8`、`i32`、指针、数组、函数类型
value.hpp	所有可以作为操作数或结果的“值”，例如常量、函数参数、全局变量、基本块、指令结果
instruction.hpp	各类指令，例如 add、`load`、`store`、`ret`、`br`、`call`
module.hpp	整个程序的容器，保存全局变量和函数，并提供遍历或打印接口


### 符号表的关系

参考项目不是用 AST 节点 → Symbol 映射，而是复用整张 SymbolTable，并在 IRBuilder 遍历 AST 时重放语义分析创建的作用域。
1. SymbolBuilder 建符号表。 它遍历 AST，创建函数、变量、参数的 Symbol，并把它们放入当前作用域。遇到退出作用域时，符号表会保留该作用域，供后续重放；`main` 则通过 insert_main() 加入符号表。
2. IrBuilder 再遍历 AST，按当前作用域查符号。 例如生成普通函数时，它从函数定义的 AST 里读出名字，用 symbol_table.get(name) 取 FuncSymbol，再从符号读取返回类型和参数。进入函数体或嵌套块时调用 replay_enter_scope()，离开时调用 replay_exit_scope()，让同名变量能按正确作用域查到。
3. 生成的 IR 值绑回符号。 创建函数、变量或参数的 IR 对象后，参考项目调用 symbol->set_ir_value(...)；之后遇到变量引用或函数调用，再从符号取回对应的 IR 值。
相关代码可以看参考项目的 [symbuilder.cpp](D:/Users/80556/Desktop/study/编译/compile/example-sysy-CPP/src/midend/symbuilder.cpp)、[symtable.cpp](D:/Users/80556/Desktop/study/编译/compile/example-sysy-CPP/src/midend/symtable.cpp) 和 [irbuilder.cpp](D:/Users/80556/Desktop/study/编译/compile/example-sysy-CPP/src/midend/irbuilder.cpp)。

所以参考项目仍然再次遍历 AST 来生成代码，也会按名字查符号；它复用的是语义阶段创建的符号和作用域，不会在代码生成时重新做一遍完整的语义检查。