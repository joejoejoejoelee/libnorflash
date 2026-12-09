cmake_minimum_required(VERSION 3.16)
project(libnorflash VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

add_executable(test_minimal tests/test_minimal.cpp)
target_include_directories(test_minimal PRIVATE include)

add_test(NAME minimal COMMAND test_minimal)  # 注册一条测试