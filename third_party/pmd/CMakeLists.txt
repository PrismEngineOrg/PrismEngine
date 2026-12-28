cmake_minimum_required(VERSION 3.20)
project(PrismModel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(prism_pmd STATIC
    src/core/binary.cpp
    src/model/pmd.cpp
    src/model/obj_importer.cpp
)
add_library(prism::pmd ALIAS prism_pmd)

target_include_directories(prism_pmd PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(pmdconv tools/pmdconv/main.cpp)
target_link_libraries(pmdconv PRIVATE prism::pmd)

enable_testing()
add_executable(prism_pmd_tests tests/test_pmd.cpp)
target_link_libraries(prism_pmd_tests PRIVATE prism::pmd)
add_test(NAME prism_pmd_tests COMMAND prism_pmd_tests)
