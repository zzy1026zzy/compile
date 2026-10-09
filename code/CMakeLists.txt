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
)

target_include_directories(Compiler PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/frontend
)