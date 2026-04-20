cmake_minimum_required(VERSION 3.20)

add_executable(hello_wasm
    hello_wasm.cpp
)

target_link_libraries(hello_wasm PRIVATE
    nexuscore
)

target_include_directories(hello_wasm PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

add_executable(wasm_runner
    wasm_runner.cpp
)

target_link_libraries(wasm_runner PRIVATE
    nexuscore
)

target_include_directories(wasm_runner PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)
