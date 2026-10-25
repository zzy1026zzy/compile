cmake_minimum_required(VERSION 3.15)
project(CompilerTests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    # 当前tokenTable.cpp依赖间接包含ostream，测试构建补齐该头文件
    add_compile_options(/utf-8 /FIostream)
else()
    add_compile_options(-include ostream)
endif()

# 测试入口单独编译，不修改课程提交用的main.cpp
set(FRONTEND_SOURCES
    ../code/frontend/tokenTable.cpp
    ../code/frontend/token.cpp
    ../code/frontend/lexer.cpp
    ../code/frontend/ast.cpp
    ../code/frontend/parser.cpp
)
foreach(STAGE Lexer Parser)
    add_executable(${STAGE}Test frontend_driver.cpp ${FRONTEND_SOURCES})
    target_include_directories(${STAGE}Test PRIVATE ../code)
endforeach()
target_compile_definitions(LexerTest PRIVATE TEST_LEXER)
add_subdirectory(../code compiler)

# 单配置、多配置生成器都使用同一个可执行文件目录
foreach(TARGET LexerTest ParserTest Compiler)
    set_target_properties(${TARGET} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
    )
endforeach()
