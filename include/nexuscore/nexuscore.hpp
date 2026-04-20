#pragma once

/**
 * NexusCore - High-Performance WebAssembly Runtime with JIT Compilation
 * 
 * A comprehensive WebAssembly runtime featuring:
 * - WebAssembly binary parser (.wasm)
 * - Stack-based instruction execution
 * - JIT compilation to x86-64/AArch64 using LLVM ORC
 * - WebAssembly System Interface (WASI)
 * - Linear memory management
 * - Table and function handling
 * - Exception handling (WASM exception proposal)
 * - Garbage collection support
 * - Multi-threading with shared memory
 */

#include "nexuscore_config.h"
#include "types.hpp"
#include "value.hpp"
#include "trap.hpp"
#include "module.hpp"
#include "instance.hpp"
#include "store.hpp"
#include "executor.hpp"
#include "linker.hpp"
#include "jit/compiler.hpp"
#include "wasi/wasi.hpp"
#include "memory/linear_memory.hpp"
#include "gc/gc.hpp"
#include "threading/thread_manager.hpp"

namespace nexuscore {

/**
 * @brief Main NexusCore runtime engine
 * 
 * NexusCore provides a complete WebAssembly runtime with JIT compilation,
 * WASI support, and advanced features like GC and multi-threading.
 */
class NexusCore {
public:
    NexusCore();
    ~NexusCore();

    // Disable copying
    NexusCore(const NexusCore&) = delete;
    NexusCore& operator=(const NexusCore&) = delete;

    // Module management
    std::unique_ptr<module> parse_module(const std::vector<uint8_t>& wasm_binary);
    std::unique_ptr<module> parse_module(const std::string& wasm_path);
    
    instance_ptr instantiate(module_ptr mod);
    instance_ptr instantiate(const std::vector<uint8_t>& wasm_binary);

    // Function invocation
    template<typename T>
    T call(instance_ptr inst, const std::string& func_name, std::span<value> args);
    
    template<typename T>
    T call(const std::vector<uint8_t>& wasm_binary, const std::string& func_name, 
           std::span<value> args);

    // Memory access
    span<uint8_t> get_memory(instance_ptr inst);
    void set_memory(instance_ptr inst, span<const uint8_t> data, uint32_t offset = 0);

    // Configuration
    void set_jit_enabled(bool enabled);
    void set_gc_enabled(bool enabled);
    void set_wasi_enabled(bool enabled);
    void set_max_memory_size(size_t max_size);
    void set_optimization_level(int level);

    // Runtime state
    store& get_store() { return store_; }
    const store& get_store() const { return store_; }

    // Statistics
    struct statistics {
        uint64_t functions_compiled = 0;
        uint64_t instructions_executed = 0;
        uint64_t memory_allocated = 0;
        uint64_t gc_collections = 0;
        double compilation_time_ms = 0.0;
        double execution_time_ms = 0.0;
    };
    
    statistics get_statistics() const;
    void reset_statistics();

private:
    store store_;
    std::unique_ptr<jit::compiler> jit_compiler_;
    std::unique_ptr<wasi::runtime> wasi_runtime_;
    std::unique_ptr<gc::collector> gc_collector_;
    std::unique_ptr<threading::thread_manager> thread_manager_;
    
    statistics stats_;
    bool jit_enabled_ = true;
    bool gc_enabled_ = true;
    bool wasi_enabled_ = true;
};

// Template implementations
template<typename T>
T NexusCore::call(instance_ptr inst, const std::string& func_name, std::span<value> args) {
    auto func = inst->get_export_function(func_name);
    if (!func) {
        throw trap("Function not found: " + func_name);
    }
    
    auto result = executor::execute(inst, func, args);
    if (result.empty()) {
        return T{};
    }
    
    return result[0].get<T>();
}

template<typename T>
T NexusCore::call(const std::vector<uint8_t>& wasm_binary, const std::string& func_name,
                  std::span<value> args) {
    auto inst = instantiate(wasm_binary);
    return call<T>(inst, func_name, args);
}

} // namespace nexuscore
