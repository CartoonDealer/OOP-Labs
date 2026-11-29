cmake_minimum_required(VERSION 3.10)
project(shop_lab3 CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/utf-8)
else()
    add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

set(SHOP_DIR "${CMAKE_SOURCE_DIR}/OOP Lab1")
file(GLOB SHOP_SOURCES "${SHOP_DIR}/*.cpp")
list(REMOVE_ITEM SHOP_SOURCES "${SHOP_DIR}/main.cpp")

add_library(shop_core STATIC ${SHOP_SOURCES})
target_include_directories(shop_core PUBLIC "${SHOP_DIR}")

add_executable(shop_lab3 "${SHOP_DIR}/main.cpp")
target_link_libraries(shop_lab3 shop_core)

add_executable(run_tests tests/run_tests.cpp)
target_link_libraries(run_tests shop_core)

enable_testing()
add_test(NAME shop_tests COMMAND run_tests)
