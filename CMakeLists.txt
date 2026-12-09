cmake_minimum_required(VERSION 3.16)
project(libnorflash VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

add_executable(test_minimal tests/test_minimal.cpp)
add_executable(test_mock tests/test_mock.cpp)
add_executable(test_chip tests/test_chip.cpp)
target_include_directories(test_minimal PRIVATE include)
target_include_directories(test_mock PRIVATE include backend)
target_include_directories(test_chip PRIVATE include backend)

add_test(NAME minimal COMMAND test_minimal)  # 注册一条测试
add_test(NAME mock COMMAND test_mock)
add_test(NAME chip COMMAND test_chip)