cmake_minimum_required(VERSION 3.16)
project(libnorflash VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

enable_testing()

add_library(norflash src/norflash.cpp)
target_include_directories(norflash PUBLIC include)   # PUBLIC = 链接它的 target 自动获得 include
target_link_libraries(norflash PUBLIC Threads::Threads)

# //////TEST////////////////////////////////////////////////////////////////////

add_executable(test_chip tests/test_chip.cpp)
target_link_libraries(test_chip PRIVATE norflash)

add_executable(test_busy tests/test_busy.cpp)
target_include_directories(test_busy PRIVATE backend)
target_link_libraries(test_busy PRIVATE norflash)

add_executable(test_write tests/test_write.cpp)
target_include_directories(test_write PRIVATE backend)
target_link_libraries(test_write PRIVATE norflash)

add_executable(test_read tests/test_read.cpp)
target_include_directories(test_read PRIVATE backend)
target_link_libraries(test_read PRIVATE norflash)

add_executable(test_erase tests/test_erase.cpp)
target_include_directories(test_erase PRIVATE backend)
target_link_libraries(test_erase PRIVATE norflash)

add_executable(test_sfdp tests/test_sfdp.cpp)
target_include_directories(test_sfdp PRIVATE backend)
target_link_libraries(test_sfdp PRIVATE norflash)

add_executable(test_bfp tests/test_bfp.cpp)
target_include_directories(test_bfp PRIVATE backend)
target_link_libraries(test_bfp PRIVATE norflash)


add_test(NAME chip COMMAND test_chip)
add_test(NAME busy COMMAND test_busy)
add_test(NAME write COMMAND test_write)
add_test(NAME read COMMAND test_read)
add_test(NAME erase COMMAND test_erase)
add_test(NAME sfdp COMMAND test_sfdp)
add_test(NAME bfp COMMAND test_bfp)
# //////TEST////////////////////////////////////////////////////////////////////
