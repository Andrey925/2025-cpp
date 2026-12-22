cmake_minimum_required(VERSION 3.16)

project(lablog LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ENABLE_SANITIZERS "Enable ASan and UBSan" OFF)

if(ENABLE_SANITIZERS)
    add_compile_options(
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
    )

    add_link_options(-fsanitize=address,undefined)
endif()

add_library(lablog STATIC
        src/checksum.cpp
        src/journal.cpp
        src/lablog.cpp

        include/lablog/checksum.hpp
        include/lablog/error.hpp
        include/lablog/journal.hpp
        include/lablog/lablog.hpp
)

target_include_directories(lablog PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(lablog PRIVATE
        -Wall -Wextra -Wpedantic
)

enable_testing()

add_executable(unit_tests
        tests/test_main.cpp
        tests/test_checksum.cpp
        tests/test_logger.cpp
        tests/test_journal.cpp
        tests/test_cache.cpp
        tests/test_recovery.cpp
        tests/test_model.cpp
        tests/test_crash.cpp
)

target_link_libraries(unit_tests PRIVATE lablog)

target_compile_options(unit_tests PRIVATE
        -Wall -Wextra -Wpedantic
)

add_test(NAME unit_tests COMMAND unit_tests)
add_executable(lablog_demo examples/demo.cpp)

target_link_libraries(lablog_demo PRIVATE lablog)

target_compile_options(lablog_demo PRIVATE
        -Wall -Wextra -Wpedantic
)