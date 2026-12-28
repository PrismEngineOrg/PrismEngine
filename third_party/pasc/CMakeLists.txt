cmake_minimum_required(VERSION 3.20)
project(PrismAnimArchive LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Core library: prism::pasc
add_library(prism_pasc STATIC
    src/core/binary.cpp
    src/core/compression.cpp
    src/anim/schema.cpp
    src/anim/lexer.cpp
    src/anim/parser.cpp
    src/anim/type_checker.cpp
    src/anim/compiler.cpp
    src/anim/pac_writer.cpp
    src/anim/pac_reader.cpp
    src/anim/vm.cpp
)
add_library(prism::pasc ALIAS prism_pasc)

target_include_directories(prism_pasc PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# pasc CLI tool
add_executable(pasc tools/pasc/main.cpp)
target_link_libraries(pasc PRIVATE prism::pasc)

# CMake helper for embedding .pac files
include(cmake/EmbedPac.cmake)

# Tests
enable_testing()
add_executable(prism_tests
    tests/test_main.cpp
    tests/test_lexer_parser.cpp
    tests/test_pac_vm.cpp
)
target_link_libraries(prism_tests PRIVATE prism::pasc)

# Generate an embedded .pac header for Phase 5 verification
set(TEST_PAS_FILE ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample.pas)
set(TEST_PAC_FILE ${CMAKE_CURRENT_BINARY_DIR}/generated/sample.pac)
set(TEST_EMBED_HPP ${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_sample_pac.hpp)

file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/generated)

add_custom_command(
    OUTPUT ${TEST_PAC_FILE}
    COMMAND $<TARGET_FILE:pasc> compile ${TEST_PAS_FILE} -o ${TEST_PAC_FILE}
    DEPENDS pasc ${TEST_PAS_FILE}
    COMMENT "Compiling sample.pas to sample.pac"
)

prism_embed_pac(
    INPUT ${TEST_PAC_FILE}
    OUTPUT ${TEST_EMBED_HPP}
    SYMBOL kEmbeddedSamplePac
)

add_custom_target(generate_embedded_pac DEPENDS ${TEST_EMBED_HPP})
add_dependencies(prism_tests generate_embedded_pac)
target_include_directories(prism_tests PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

add_test(NAME prism_tests COMMAND prism_tests)
