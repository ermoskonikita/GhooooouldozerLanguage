cmake_minimum_required(VERSION 3.16)

project(VirtualMachine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SOURCES
    src/main.cpp
    src/Assembler.cpp
    src/Lexer.cpp
    src/Parser.cpp
    src/Virtual_Machine.cpp
)

set(HEADERS
    include/Assembler.h
    include/Lexer.h
    include/OpCode.h
    include/Parser.h
    include/Token.h
    include/Virtual_Machine.h
    include/MethodID.h
    include/TypeInfo.h
)

add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

target_include_directories(${PROJECT_NAME} PRIVATE include)

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(CMAKE_CONFIGURATION_TYPES)
    set(OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>")
else()
    set(OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}")
endif()

add_custom_target(copy_script ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/script/code.txt"
        "${OUTPUT_DIR}/code.txt"
)

add_dependencies(${PROJECT_NAME} copy_script)