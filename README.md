# 2026编译实验

9.22 完成文法解读的6个案例覆盖

cmake -S code -B code/build
cmake --build code/build

& '.\code\build\Compiler.exe'

10.1 完成词法分析的内容，并完成对拍器测试

10.9 完成语法分析和语法树构建的部分

TODO：实现i,j,k的错误处理，确认括号闭合是否有问题

重载两类输出函数来保证可以输出普通节点和叶子节点
