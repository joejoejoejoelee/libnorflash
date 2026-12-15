cmake_minimum_required(VERSION 3.16)
project(libnorflash VERSION 0.1.0 LANGUAGES CXX)

option(BUILD_TESTS "Build test programs" ON)
option(ENABLE_FILEIO "Enable file IO module" ON)
file(GLOB_RECURSE norflash_TESTS tests/*.cpp)
file(GLOB_RECURSE norflash_HEADERS include/norflash/*.h)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)
enable_testing()

set(NORFLASH_SOURCES src/norflash.cpp)
if(ENABLE_FILEIO)
    list(APPEND NORFLASH_SOURCES src/fileio.cpp)
endif()

add_library(norflash ${NORFLASH_SOURCES})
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

if(NOT ENABLE_FILEIO)
    list(REMOVE_ITEM norflash_HEADERS include/norflash/fileio.h)
endif()
set(NORFLASH_PUBLIC_HEADERS ${norflash_HEADERS})
install(FILES ${NORFLASH_PUBLIC_HEADERS} DESTINATION include/norflash)
install(FILES backend/spidev/spidev_backend.h
        DESTINATION include/backend/spidev)

# //////TEST////////////////////////////////////////////////////////////////////
if(BUILD_TESTS)
    # fileio 关闭时排除对应测试
   if(NOT ENABLE_FILEIO)
       list(REMOVE_ITEM norflash_TESTS tests/test_fileio.cpp)
   endif()

    foreach(TEST_SOURCE ${norflash_TESTS})
        get_filename_component(TEST_PROGRAM ${TEST_SOURCE} NAME_WE)
        add_executable(${TEST_PROGRAM} ${TEST_SOURCE})
        target_include_directories(${TEST_PROGRAM}  PRIVATE backend)
        target_link_libraries(${TEST_PROGRAM} norflash)
        add_test(NAME ${TEST_PROGRAM} COMMAND ${TEST_PROGRAM})
        set(TEST_PROGRAMS ${TEST_PROGRAMS} ${TEST_PROGRAM})
    endforeach()
    add_custom_target(tests DEPENDS norflash ${TEST_PROGRAMS})
endif()

# //////TEST////////////////////////////////////////////////////////////////////
