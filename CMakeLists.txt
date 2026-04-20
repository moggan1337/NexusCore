cmake_minimum_required(VERSION 3.20)
project(NexusCore VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Compiler flags
if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -O3 -march=native)
endif()

# Dependencies
find_package(LLVM REQUIRED CONFIG)
include_directories(${LLVM_INCLUDE_DIRS})
link_directories(${LLVM_BUILD_LIBRARY_DIR})

# Optional dependencies
find_package(Threads REQUIRED)

# Configuration header
configure_file(
    ${CMAKE_SOURCE_DIR}/include/nexuscore/nexuscore_config.h.in
    ${CMAKE_BINARY_DIR}/include/nexuscore/nexuscore_config.h
)

include_directories(
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_BINARY_DIR}/include
)

# Core sources
set(CORE_SOURCES
    src/runtime/nexuscore.cpp
    src/runtime/instance.cpp
    src/runtime/store.cpp
    src/runtime/executor.cpp
    src/runtime/linker.cpp
)

# WASM parser sources
set(WASM_SOURCES
    src/wasm/binary_parser.cpp
    src/wasm/validator.cpp
    src/wasm/types.cpp
    src/wasm/instructions.cpp
    src/wasm/sections.cpp
)

# JIT sources
set(JIT_SOURCES
    src/jit/compiler.cpp
    src/jit/x86_64_backend.cpp
    src/jit/aarch64_backend.cpp
    src/jit/llvm_jit.cpp
    src/jit/compiler_globals.cpp
)

# WASI sources
set(WASI_SOURCES
    src/wasi/wasi.cpp
    src/wasi/clock.cpp
    src/wasi/filesystem.cpp
    src/wasi/random.cpp
)

# Memory sources
set(MEMORY_SOURCES
    src/memory/linear_memory.cpp
    src/memory/gc_heap.cpp
    src/memory/stack.cpp
)

# Threading sources
set(THREADING_SOURCES
    src/threading/thread_manager.cpp
    src/threading/atomics.cpp
    src/threading/thread_local.cpp
)

# Utility sources
set(UTILS_SOURCES
    src/utils/logger.cpp
    src/utils/arena.cpp
)

# Create library
add_library(nexuscore STATIC
    ${CORE_SOURCES}
    ${WASM_SOURCES}
    ${JIT_SOURCES}
    ${WASI_SOURCES}
    ${MEMORY_SOURCES}
    ${THREADING_SOURCES}
    ${UTILS_SOURCES}
)

target_link_libraries(nexuscore PRIVATE
    LLVM::Core
    LLVM::ExecutionEngine
    LLVM::IRReader
    LLVM::Target
    LLVM::X86Target
    LLVM::AArch64Target
    Threads::Threads
)

# Tests
enable_testing()
add_subdirectory(tests)

# Benchmarks
add_subdirectory(benchmarks)

# Examples
add_subdirectory(examples)

# Documentation
add_custom_target(docs ALL
    COMMAND doxygen ${CMAKE_SOURCE_DIR}/docs/Doxyfile
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

# Installation
install(TARGETS nexuscore
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(DIRECTORY include/nexuscore/
    DESTINATION include/nexuscore
)

# Export
export(TARGETS nexuscore
    FILE "${CMAKE_BINARY_DIR}/NexusCoreTargets.cmake"
)
