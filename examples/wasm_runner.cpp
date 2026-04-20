/**
 * @file wasm_runner.cpp
 * @brief WebAssembly file runner
 */

#include "nexuscore/nexuscore.hpp"
#include <iostream>
#include <fstream>
#include <vector>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <wasm_file> [function] [args...]\n";
        return 1;
    }
    
    std::string filename = argv[1];
    std::string function = argc > 2 ? argv[2] : "_start";
    
    std::cout << "NexusCore WebAssembly Runner\n";
    std::cout << "============================\n\n";
    
    std::cout << "Loading: " << filename << "\n";
    std::cout << "Function: " << function << "\n\n";
    
    // Read the file
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open file: " << filename << "\n";
        return 1;
    }
    
    std::vector<uint8_t> wasm_binary(
        std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>()
    );
    
    std::cout << "File size: " << wasm_binary.size() << " bytes\n\n";
    
    // Create runtime
    nexuscore::NexusCore runtime;
    runtime.set_jit_enabled(true);
    runtime.set_wasi_enabled(true);
    
    // Parse module
    auto mod = runtime.parse_module(wasm_binary);
    if (!mod) {
        std::cerr << "Error: Failed to parse module\n";
        return 1;
    }
    
    std::cout << "Module parsed successfully.\n";
    std::cout << "Exports: ";
    for (const auto& exp : mod->exports) {
        std::cout << exp.name << " ";
    }
    std::cout << "\n\n";
    
    // Instantiate
    auto instance = runtime.instantiate(mod);
    if (!instance) {
        std::cerr << "Error: Failed to instantiate module\n";
        return 1;
    }
    
    std::cout << "Module instantiated successfully.\n\n";
    
    // Try to call the function
    std::cout << "Executing function: " << function << "\n";
    
    // Note: This is a simplified example
    // In reality, you would need to parse arguments and call with proper types
    
    return 0;
}
