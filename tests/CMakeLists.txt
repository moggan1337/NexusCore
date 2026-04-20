cmake_minimum_required(VERSION 3.20)

# Tests
add_executable(nexuscore_tests
    test_main.cpp
    test_parser.cpp
    test_validator.cpp
    test_executor.cpp
    test_jit.cpp
    test_memory.cpp
    test_wasi.cpp
)

target_link_libraries(nexuscore_tests PRIVATE
    nexuscore
    pthread
)

target_include_directories(nexuscore_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

add_test(NAME nexuscore_tests COMMAND nexuscore_tests)
