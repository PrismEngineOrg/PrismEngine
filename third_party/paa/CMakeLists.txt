cmake_minimum_required(VERSION 3.20)
project(PrismArchive LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(prism_paa STATIC
    src/core/binary.cpp
    src/core/compression.cpp
    src/archive/paa.cpp
)
add_library(prism::paa ALIAS prism_paa)

target_include_directories(prism_paa PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(paapack tools/paapack/main.cpp)
target_link_libraries(paapack PRIVATE prism::paa)

enable_testing()
add_executable(prism_paa_tests
    tests/test_main.cpp
    tests/test_paa.cpp
)
target_link_libraries(prism_paa_tests PRIVATE prism::paa)
add_test(NAME prism_paa_tests COMMAND prism_paa_tests)
