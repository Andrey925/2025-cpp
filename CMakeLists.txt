cmake_minimum_required(VERSION 3.16)

project(WaveBench VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)

option(ENABLE_SANITIZERS "Enable ASan and UBSan" OFF)
option(ENABLE_TSAN "Enable ThreadSanitizer" OFF)

if(ENABLE_SANITIZERS AND ENABLE_TSAN)
    message(FATAL_ERROR "ASan and TSan cannot be enabled together")
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(
            -Wall
            -Wextra
            -Wpedantic
            -ffp-contract=off
    )

    if(ENABLE_SANITIZERS)
        add_compile_options(
                -fsanitize=address,undefined
                -fno-omit-frame-pointer
        )

        add_link_options(
                -fsanitize=address,undefined
        )
    endif()

    if(ENABLE_TSAN)
        add_compile_options(
                -fsanitize=thread
                -fno-omit-frame-pointer
        )

        add_link_options(
                -fsanitize=thread
        )
    endif()
endif()

add_library(wavebench STATIC
        src/config.cpp
        src/kernel.cpp
        src/regions.cpp
        src/parallel.cpp
        src/frame.cpp
        src/bench.cpp
)

target_include_directories(wavebench
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(wavebench
        PUBLIC Threads::Threads
)

add_executable(wavebench_demo
        app/main.cpp
)

target_link_libraries(wavebench_demo
        PRIVATE wavebench
)

enable_testing()

add_executable(unit_tests
        tests/test_main.cpp
        tests/oracle.cpp
        tests/test_config.cpp
        tests/test_kernel.cpp
        tests/test_boundaries.cpp
        tests/test_physics.cpp
        tests/test_control.cpp
    tests/test_regions.cpp
        tests/test_parallel.cpp
        tests/test_stop.cpp
        tests/test_failure.cpp
        tests/test_snapshot.cpp
        tests/test_metrics.cpp
        tests/test_stress.cpp
)

target_include_directories(unit_tests
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/tests
)

target_link_libraries(unit_tests
        PRIVATE wavebench
)

add_test(NAME unit_tests COMMAND unit_tests)