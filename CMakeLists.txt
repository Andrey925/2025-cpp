cmake_minimum_required(VERSION 3.16)

project(jilog LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ENABLE_SANITIZERS "Enable ASan and UBSan" OFF)

if(ENABLE_SANITIZERS)
    add_compile_options(
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
    )

    add_link_options(
            -fsanitize=address,undefined
    )
endif()

add_library(jilog STATIC
        src/error.cpp
        src/node.cpp
        src/reader.cpp
        src/writer.cpp

        include/jilog/error.hpp
        include/jilog/node.hpp
        include/jilog/reader.hpp
        include/jilog/writer.hpp
)

target_include_directories(jilog PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(jilog PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
enable_testing()

add_executable(unit_tests
        tests/test_node.cpp
        tests/test_reader.cpp
        tests/test_fuzz.cpp
        tests/test_oracle.cpp
)

target_link_libraries(unit_tests PRIVATE jilog)

target_compile_options(unit_tests PRIVATE
        -Wall -Wextra -Wpedantic
)

add_test(NAME unit_tests COMMAND unit_tests)
add_executable(jilog_demo examples/demo.cpp)

target_link_libraries(jilog_demo PRIVATE jilog)

target_compile_options(jilog_demo PRIVATE
        -Wall -Wextra -Wpedantic
)