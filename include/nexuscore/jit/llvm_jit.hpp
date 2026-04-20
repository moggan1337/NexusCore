#pragma once

/**
 * @file llvm_jit.hpp
 * @brief LLVM ORC JIT integration for WebAssembly
 */

#include "compiler.hpp"
#include <memory>
#include <string>
#include <functional>

namespace llvm {
class LLVMContext;
class Module;
class ExecutionEngine;
class TargetMachine;
class Function;
class Value;
class Type;
class IRBuilder;
} // namespace llvm

namespace nexuscore::jit {

/**
 * @brief LLVM ORC JIT Compiler
 * 
 * Uses LLVM's ORC (On Request Compilation) JIT API to compile
 * WebAssembly functions to native machine code with advanced
 * optimizations.
 */
class llvm_jit {
public:
    /**
     * @brief Construct LLVM JIT compiler
     * @param opt_level Optimization level (0-3)
     * @param triple Target triple (e.g., "x86_64-unknown-unknown")
     */
    llvm_jit(int opt_level = 3, const std::string& triple = "");
    ~llvm_jit();
    
    // Disable copying
    llvm_jit(const llvm_jit&) = delete;
    llvm_jit& operator=(const llvm_jit&) = delete;
    
    // ============================================================================
    // Compilation
    // ============================================================================
    
    /**
     * @brief Compile a WebAssembly function to native code
     */
    result<compiled_function_ptr> compile(const func_body& body,
                                        const func_type& type,
                                        module_ptr mod,
                                        instance_ptr inst);
    
    /**
     * @brief Compile a module to native code
     */
    result<void> compile_module(module_ptr mod, instance_ptr inst);
    
    /**
     * @brief Get compiled function address
     */
    void* get_function_address(const std::string& name);
    
    /**
     * @brief Add a named function that can be called from compiled code
     */
    void add_external_symbol(const std::string& name, void* address);
    
    /**
     * @brief Remove an external symbol
     */
    void remove_external_symbol(const std::string& name);
    
    // ============================================================================
    // Configuration
    // ============================================================================
    
    void set_optimization_level(int level);
    int get_optimization_level() const { return opt_level_; }
    
    void set_target_triple(const std::string& triple);
    const std::string& get_target_triple() const { return triple_; }
    
    // ============================================================================
    // Low-level LLVM API access
    // ============================================================================
    
    /**
     * @brief Get the LLVM context
     */
    llvm::LLVMContext& get_context();
    
    /**
     * @brief Get the current module
     */
    llvm::Module* get_module();
    
    /**
     * @brief Get the execution engine
     */
    llvm::ExecutionEngine* get_engine();
    
    /**
     * @brief Get the target machine
     */
    llvm::TargetMachine* get_target_machine();
    
    // ============================================================================
    // IR generation helpers
    // ============================================================================
    
    /**
     * @brief Create a function type in LLVM
     */
    llvm::Function* create_function_type(const func_type& wasm_type);
    
    /**
     * @brief Create a function declaration
     */
    llvm::Function* create_function(const std::string& name, llvm::Function* func_type);
    
    /**
     * @brief Get the IR builder
     */
    llvm::IRBuilder* get_builder() { return builder_; }
    
    // ============================================================================
    // Memory management
    // ============================================================================
    
    /**
     * @brief Allocate executable memory
     */
    void* alloc_executable(size_t size);
    
    /**
     * @brief Free executable memory
     */
    void free_executable(void* ptr, size_t size);
    
    /**
     * @brief Make memory executable
     */
    void make_executable(void* ptr, size_t size);
    
    /**
     * @brief Flush instruction cache
     */
    void flush_icache(void* ptr, size_t size);
    
    // ============================================================================
    // Control
    // ============================================================================
    
    /**
     * @brief Clear all compiled code
     */
    void clear();
    
    /**
     * @brief Check if LLVM is initialized
     */
    bool is_initialized() const { return initialized_; }
    
private:
    int opt_level_;
    std::string triple_;
    bool initialized_ = false;
    
    std::unique_ptr<llvm::LLVMContext> context_;
    std::unique_ptr<llvm::Module> module_;
    std::unique_ptr<llvm::ExecutionEngine> engine_;
    std::unique_ptr<llvm::TargetMachine> target_machine_;
    std::unique_ptr<llvm::IRBuilder> builder_;
    
    // Memory allocations
    std::vector<std::pair<void*, size_t>> allocations_;
    
    void initialize();
    void create_target_machine();
    void create_execution_engine();
    
    // IR generation
    void generate_function_body(llvm::Function* func, const func_body& body,
                                const func_type& type, module_ptr mod);
    
    void generate_instruction(llvm::Function* func, const instruction& inst,
                            llvm::IRBuilder* builder, module_ptr mod);
    
    // Helper methods for instruction generation
    llvm::Value* generate_load(llvm::Value* addr, llvm::Type* type, llvm::IRBuilder* builder);
    void generate_store(llvm::Value* addr, llvm::Value* value, llvm::IRBuilder* builder);
    
    llvm::Value* generate_i32_constant(int32_t val, llvm::IRBuilder* builder);
    llvm::Value* generate_i64_constant(int64_t val, llvm::IRBuilder* builder);
    llvm::Value* generate_f32_constant(float val, llvm::IRBuilder* builder);
    llvm::Value* generate_f64_constant(double val, llvm::IRBuilder* builder);
    
    // Binary operations
    llvm::Value* generate_binary_op(const instruction& inst, llvm::IRBuilder* builder);
    
    // Memory operations
    llvm::Value* generate_memory_load(const instruction& inst, llvm::IRBuilder* builder,
                                      module_ptr mod);
    void generate_memory_store(const instruction& inst, llvm::IRBuilder* builder,
                              module_ptr mod);
    
    // Control flow
    void generate_br(const instruction& inst, llvm::Function* func, 
                    llvm::IRBuilder* builder);
    void generate_call(const instruction& inst, llvm::Function* func,
                      llvm::IRBuilder* builder, module_ptr mod);
    
    // Type conversions
    llvm::Value* generate_conversion(const instruction& inst, llvm::IRBuilder* builder);
    
    // Helper to get LLVM type for WebAssembly type
    llvm::Type* get_llvm_type(val_type type);
    
    // Helper to get runtime pointer types
    llvm::Type* get_ptr_type();
    llvm::Type* get_mem_ptr_type();
    llvm::Type* get_stack_ptr_type();
    
    // Intrinsic function generation
    void generate_intrinsic_call(const std::string& name, 
                               std::vector<llvm::Value*> args,
                               llvm::IRBuilder* builder);
    
    // Trap handling
    void generate_trap(llvm::Function* func, llvm::IRBuilder* builder,
                      const std::string& trap_name);
};

/**
 * @brief Helper to convert WebAssembly types to LLVM types
 */
class type_converter {
public:
    explicit type_converter(llvm::LLVMContext& context);
    
    llvm::Type* operator()(val_type type);
    llvm::Type* get_pointer_type() const;
    llvm::Type* get_mem_pointer_type() const;
    
private:
    llvm::LLVMContext& context_;
    std::unordered_map<val_type, llvm::Type*> type_cache_;
    llvm::Type* ptr_type_ = nullptr;
    llvm::Type* mem_ptr_type_ = nullptr;
};

/**
 * @brief WebAssembly intrinsic functions exposed to LLVM
 */
class intrinsic_functions {
public:
    /**
     * @brief Register intrinsic functions with a module
     */
    static void register_intrinsics(llvm::Module* module);
    
    // Memory intrinsics
    static const char* mem_load_i32;
    static const char* mem_load_i64;
    static const char* mem_load_f32;
    static const char* mem_load_f64;
    static const char* mem_store_i32;
    static const char* mem_store_i64;
    static const char* mem_store_f32;
    static const char* mem_store_f64;
    
    // Trap intrinsics
    static const char* trap_unreachable;
    static const char* trap_div_by_zero;
    static const char* trap_invalid_conversion;
    static const char* trap_oob_memory;
    static const char* trap_oob_table;
    static const char* trap_stack_overflow;
    static const char* trap_integer_overflow;
    
    // Runtime support
    static const char* alloc_stack;
    static const char* dealloc_stack;
    static const char* check_stack_overflow;
    static const char* get_memory_base;
    static const char* get_memory_size;
    static const char* grow_memory;
    
    // Reference intrinsics
    static const char* ref_null;
    static const char* ref_is_null;
    static const char* ref_func;
    
    // Atomic intrinsics
    static const char* atomic_fence;
    static const char* atomic_load_i32;
    static const char* atomic_store_i32;
    static const char* atomic_rmw_add_i32;
    static const char* atomic_rmw_sub_i32;
    static const char* atomic_rmw_and_i32;
    static const char* atomic_rmw_or_i32;
    static const char* atomic_rmw_xor_i32;
    static const char* atomic_rmw_xchg_i32;
    static const char* atomic_rmw_cmpxchg_i32;
    
    // Table intrinsics
    static const char* table_get;
    static const char* table_set;
    static const char* table_size;
    static const char* table_grow;
    
    // GC intrinsics
    static const char* gc_alloc;
    static const char* gc_collect;
    static const char* gc_mark;
    static const char* gc_write_barrier;
};

/**
 * @brief LLVM optimization passes configuration
 */
struct optimization_pass_config {
    bool enable_inline = true;
    bool enable_loop_unroll = true;
    bool enable_loop_vectorize = true;
    bool enable_slp_vectorize = true;
    bool enable_gvn = true;
    bool enable_memcpyopt = true;
    bool enable_dse = true;
    bool enable_reassociate = true;
    bool enable_cfg_simplify = true;
    bool enable_licm = true;
    
    std::vector<std::string> custom_passes;
    std::vector<std::string> custom_loop_passes;
};

/**
 * @brief Configure LLVM optimization passes
 */
class optimization_pipeline {
public:
    explicit optimization_pipeline(llvm::TargetMachine* tm, int opt_level);
    
    void add_pass(const std::string& pass_name);
    void apply(llvm::Module* module);
    
private:
    llvm::TargetMachine* target_machine_;
    int opt_level_;
    std::vector<std::string> passes_;
    
    void configure_standard_passes();
};

} // namespace nexuscore::jit
