cmake_minimum_required(VERSION 3.16)
project(libnorflash VERSION 0.1.0 LANGUAGES CXX)

option(BUILD_TESTS "Build test programs" ON)
file(GLOB_RECURSE norflash_TESTS tests/*.cpp)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)

add_library(norflash src/norflash.cpp)
target_include_directories(norflash PUBLIC include)   # PUBLIC = 链接它的 target 自动获得 include
target_link_libraries(norflash PUBLIC Threads::Threads)

add_library(norflash_spidev backend/spidev/spidev_backend.cpp)
target_include_directories(norflash_spidev PUBLIC include backend)
target_link_libraries(norflash_spidev PUBLIC norflash)

add_executable(norflash_cli cli/norflash_cli.cpp)
target_link_libraries(norflash_cli PRIVATE norflash_spidev)

# //////INSTALL/////////////////////////////////////////////////////////////////
# 交叉编译产物默认不装系统，由 --prefix 指定安装目录
install(TARGETS norflash norflash_spidev
        ARCHIVE DESTINATION lib)
install(TARGETS norflash_cli
        RUNTIME DESTINATION bin)
install(DIRECTORY include/ DESTINATION include)                 # include/norflash/*.h
install(FILES backend/spidev/spidev_backend.h
        DESTINATION include/backend/spidev)

# //////TEST////////////////////////////////////////////////////////////////////
if(BUILD_TESTS)
    foreach(TEST_SOURCE ${norflash_TESTS})
        get_filename_component(TEST_PROGRAM ${TEST_SOURCE} NAME_WE)
        add_executable(${TEST_PROGRAM} ${TEST_SOURCE})
        target_include_directories(${TEST_PROGRAM}  PRIVATE backend)
        target_link_libraries(${TEST_PROGRAM} norflash)
        set(TEST_PROGRAMS ${TEST_PROGRAMS} ${TEST_PROGRAM})
    endforeach()
    add_custom_target(tests DEPENDS norflash ${TEST_PROGRAMS})
endif()

# //////TEST////////////////////////////////////////////////////////////////////
