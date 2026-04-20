cmake_minimum_required(VERSION 3.20)

add_executable(benchmark_main
    benchmark_main.cpp
)

target_link_libraries(benchmark_main PRIVATE
    nexuscore
)

target_include_directories(benchmark_main PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)
