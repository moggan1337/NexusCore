/**
 * @file benchmark_main.cpp
 * @brief Benchmark suite for NexusCore
 */

#include "nexuscore/nexuscore.hpp"
#include "nexuscore/utils/logger.hpp"
#include <chrono>
#include <iostream>
#include <iomanip>

using namespace nexuscore;

void benchmark_module_parsing() {
    std::cout << "Benchmark: Module Parsing\n";
    std::cout << std::string(40, '-') << "\n";
    
    // Minimal module for testing
    std::vector<uint8_t> wasm = {
        0x00, 0x61, 0x73, 0x6D,
        0x01, 0x00, 0x00, 0x00
    };
    
    auto start = std::chrono::high_resolution_clock::now();
    
    const int iterations = 100000;
    for (int i = 0; i < iterations; ++i) {
        NexusCore runtime;
        runtime.parse_module(wasm);
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    
    double avg = static_cast<double>(duration.count()) / iterations;
    std::cout << "  Iterations: " << iterations << "\n";
    std::cout << "  Total time: " << duration.count() << " μs\n";
    std::cout << "  Average: " << std::fixed << std::setprecision(2) << avg << " μs/op\n\n";
}

void benchmark_instantiation() {
    std::cout << "Benchmark: Module Instantiation\n";
    std::cout << std::string(40, '-') << "\n";
    
    std::vector<uint8_t> wasm = {
        0x00, 0x61, 0x73, 0x6D,
        0x01, 0x00, 0x00, 0x00
    };
    
    auto start = std::chrono::high_resolution_clock::now();
    
    const int iterations = 10000;
    for (int i = 0; i < iterations; ++i) {
        NexusCore runtime;
        auto mod = runtime.parse_module(wasm);
        if (mod) {
            runtime.instantiate(mod);
        }
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    
    double avg = static_cast<double>(duration.count()) / iterations;
    std::cout << "  Iterations: " << iterations << "\n";
    std::cout << "  Total time: " << duration.count() << " μs\n";
    std::cout << "  Average: " << std::fixed << std::setprecision(2) << avg << " μs/op\n\n";
}

void benchmark_memory_operations() {
    std::cout << "Benchmark: Memory Operations\n";
    std::cout << std::string(40, '-') << "\n";
    
    memory::linear_memory mem(1); // 1 page
    
    const int iterations = 1000000;
    
    // Write benchmark
    auto start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < iterations; ++i) {
        mem.set_byte(i % 65536, static_cast<uint8_t>(i));
    }
    auto end = std::chrono::high_resolution_clock::now();
    auto write_duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);
    
    // Read benchmark
    start = std::chrono::high_resolution_clock::now();
    volatile uint8_t result = 0;
    for (int i = 0; i < iterations; ++i) {
        result = mem.get_byte(i % 65536);
    }
    end = std::chrono::high_resolution_clock::now();
    auto read_duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);
    
    double write_avg = static_cast<double>(write_duration.count()) / iterations;
    double read_avg = static_cast<double>(read_duration.count()) / iterations;
    
    std::cout << "  Iterations: " << iterations << "\n";
    std::cout << "  Write average: " << std::fixed << std::setprecision(2) << write_avg << " ns/op\n";
    std::cout << "  Read average: " << std::fixed << std::setprecision(2) << read_avg << " ns/op\n";
    std::cout << "  Write throughput: " << std::fixed << std::setprecision(2) 
              << (1000.0 / write_avg) << " Mops/s\n";
    std::cout << "  Read throughput: " << std::fixed << std::setprecision(2) 
              << (1000.0 / read_avg) << " Mops/s\n\n";
}

int main() {
    std::cout << "\n";
    std::cout << "╔══════════════════════════════════════════════════════════╗\n";
    std::cout << "║           NexusCore Benchmark Suite v1.0                ║\n";
    std::cout << "╚══════════════════════════════════════════════════════════╝\n\n";
    
    benchmark_module_parsing();
    benchmark_instantiation();
    benchmark_memory_operations();
    
    std::cout << "Benchmark completed.\n";
    
    return 0;
}
