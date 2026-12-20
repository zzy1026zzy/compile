cmake_minimum_required(VERSION 3.10)
project(Compiler LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 指定需要编译的源文件
add_executable(Compiler
    main.cpp
    frontend/tokenTable.cpp
    frontend/token.cpp
    frontend/lexer.cpp
    frontend/ast.cpp
    frontend/parser.cpp
    midend/symbol.cpp
    midend/symbolList.cpp
    midend/smeAnalyzer.cpp
    midend/irBuilder.cpp
    midend/llvm/type.cpp
    midend/llvm/value.cpp
    midend/llvm/instruction.cpp
    midend/llvm/module.cpp
    backend/codeGen/codeGen.cpp
    opt/controlFlow.cpp
    opt/irOptimizer.cpp
    opt/registerAllocation.cpp
    opt/mipsOptimizer.cpp
)

target_include_directories(Compiler PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/frontend
    ${CMAKE_CURRENT_SOURCE_DIR}/midend
)

if(MSVC)
    target_compile_options(Compiler PRIVATE /utf-8)
endif()