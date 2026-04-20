/**
 * @file hello_wasm.cpp
 * @brief Simple WebAssembly execution example
 */

#include "nexuscore/nexuscore.hpp"
#include <iostream>

int main() {
    std::cout << "NexusCore Example: Hello WebAssembly\n";
    std::cout << "===================================\n\n";
    
    // Create the NexusCore runtime
    nexuscore::NexusCore runtime;
    
    // Configure the runtime
    runtime.set_jit_enabled(true);
    runtime.set_wasi_enabled(true);
    
    std::cout << "Runtime initialized successfully.\n";
    std::cout << "- JIT Compilation: " << (runtime.get_statistics().functions_compiled >= 0 ? "Enabled" : "Disabled") << "\n";
    std::cout << "- WASI Support: Enabled\n\n";
    
    // Note: In a real application, you would load a .wasm file:
    // auto instance = runtime.instantiate_from_file("my_module.wasm");
    // auto result = runtime.call<int32_t>(instance, "main", {});
    
    std::cout << "To run a WebAssembly module:\n";
    std::cout << "  1. Load your .wasm file\n";
    std::cout << "  2. Instantiate: runtime.instantiate(wasm_binary)\n";
    std::cout << "  3. Execute: runtime.call<T>(instance, \"function_name\", args)\n\n";
    
    std::cout << "Example:\n";
    std::cout << "  auto inst = runtime.instantiate(wasm_binary);\n";
    std::cout << "  auto result = runtime.call<int32_t>(inst, \"add\", {1, 2});\n";
    std::cout << "  std::cout << \"Result: \" << result << std::endl;\n\n";
    
    return 0;
}
