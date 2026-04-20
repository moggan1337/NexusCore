#pragma once

/**
 * @file compiler.hpp
 * @brief JIT compilation infrastructure
 */

#include "../types.hpp"
#include "../module.hpp"
#include "../instance.hpp"
#include <memory>
#include <functional>
#include <unordered_map>
#include <vector>

namespace nexuscore::jit {

// Forward declarations
class x86_64_backend;
class aarch64_backend;
class llvm_jit;

/**
 * @brief JIT compilation tier
 */
enum class tier {
    interpreter,    // Baseline interpreter
    baseline,       // Quick JIT compilation
    optimized       // Optimized JIT compilation
};

/**
 * @brief Compiled function handle
 */
struct compiled_function {
    void* code_ptr;
    size_t code_size;
    tier compilation_tier;
    uint64_t compile_time_ns;
    uint64_t execution_count;
    uint64_t total_execution_time_ns;
    
    compiled_function() : code_ptr(nullptr), code_size(0), 
                         compilation_tier(tier::interpreter),
                         compile_time_ns(0), execution_count(0), 
                         total_execution_time_ns(0) {}
    
    void* get_callable() const { return code_ptr; }
    
    template<typename R, typename... Args>
    R (*get_function_pointer())(Args...) const {
        return reinterpret_cast<R(*)(Args...)>(code_ptr);
    }
};

using compiled_function_ptr = std::shared_ptr<compiled_function>;

/**
 * @brief JIT compiler configuration
 */
struct compiler_config {
    bool enable_baseline = true;
    bool enable_optimized = true;
    bool enable_osr = true;          // On-stack replacement
    bool enable_inlining = true;
    bool enable_simd = true;
    bool enable_vectorization = true;
    
    int baseline_opt_level = 1;
    int optimized_opt_level = 3;
    
    size_t max_inline_size = 100;
    size_t max_inline_depth = 5;
    size_t threshold_for_optimized = 1000;  // Executions before optimizing
    
    architecture target_arch = get_host_architecture();
    
    // LLVM ORC configuration
    bool use_llvm_orc = true;
    std::string llvm_triple;
    
    compiler_config() {
#if defined(__x86_64__) || defined(_M_X64)
        target_arch = architecture::x86_64;
        llvm_triple = "x86_64-unknown-unknown";
#elif defined(__aarch64__) || defined(_M_ARM64)
        target_arch = architecture::aarch64;
        llvm_triple = "aarch64-unknown-unknown";
#endif
    }
};

/**
 * @brief JIT Compiler for WebAssembly
 * 
 * Compiles WebAssembly functions to native machine code using
 * either a custom backend or LLVM ORC JIT.
 */
class compiler {
public:
    explicit compiler(const compiler_config& config = compiler_config{});
    ~compiler();
    
    // Disable copying
    compiler(const compiler&) = delete;
    compiler& operator=(const compiler&) = delete;
    
    // ============================================================================
    // Compilation API
    // ============================================================================
    
    /**
     * @brief Compile a module
     */
    result<void> compile_module(module_ptr mod, instance_ptr inst);
    
    /**
     * @brief Compile a single function
     */
    result<compiled_function_ptr> compile_function(module_ptr mod, 
                                                    uint32_t func_idx,
                                                    instance_ptr inst,
                                                    tier t = tier::baseline);
    
    /**
     * @brief Compile to native function pointer
     */
    template<typename F>
    result<F*> compile_function_ptr(module_ptr mod, uint32_t func_idx) {
        auto compiled = compile_function(mod, func_idx, nullptr);
        if (!compiled) {
            return std::unexpected(compiled.error());
        }
        return reinterpret_cast<F*>((*compiled)->code_ptr);
    }
    
    /**
     * @brief Compile and execute (JIT-on-call)
     */
    template<typename R, typename... Args>
    result<R> compile_and_call(module_ptr mod, uint32_t func_idx, 
                               Args&&... args) {
        auto func_ptr = compile_function_ptr<R(Args...)>(mod, func_idx);
        if (!func_ptr) {
            return std::unexpected(func_ptr.error());
        }
        return (*func_ptr)(std::forward<Args>(args)...);
    }
    
    // ============================================================================
    // Compilation tiers
    // ============================================================================
    
    /**
     * @brief Baseline compilation (fast, less optimized)
     */
    result<compiled_function_ptr> compile_baseline(module_ptr mod, 
                                                    uint32_t func_idx,
                                                    instance_ptr inst);
    
    /**
     * @brief Optimized compilation (slower, highly optimized)
     */
    result<compiled_function_ptr> compile_optimized(module_ptr mod, 
                                                     uint32_t func_idx,
                                                     instance_ptr inst);
    
    /**
     * @brief On-stack replacement (upgrade interpreter to compiled)
     */
    result<void> perform_osr(instance_ptr inst, uint32_t func_idx, 
                              size_t stack_height);
    
    // ============================================================================
    // Cache management
    // ============================================================================
    
    /**
     * @brief Get compiled function from cache
     */
    compiled_function_ptr get_cached(uint32_t func_idx) const;
    
    /**
     * @brief Invalidate cache for a function
     */
    void invalidate_cache(uint32_t func_idx);
    
    /**
     * @brief Clear entire cache
     */
    void clear_cache();
    
    /**
     * @brief Get cache statistics
     */
    struct cache_stats {
        size_t num_cached_functions;
        size_t total_code_size;
        size_t cache_hits;
        size_t cache_misses;
        double hit_rate;
    };
    
    cache_stats get_cache_stats() const;
    
    // ============================================================================
    // Configuration
    // ============================================================================
    
    void set_config(const compiler_config& config);
    const compiler_config& get_config() const { return config_; }
    
    void enable(bool enabled) { enabled_ = enabled; }
    bool is_enabled() const { return enabled_; }
    
    // ============================================================================
    // Memory management
    // ============================================================================
    
    /**
     * @brief Allocate executable memory
     */
    void* alloc_code(size_t size);
    
    /**
     * @brief Free executable memory
     */
    void free_code(void* ptr, size_t size);
    
    /**
     * @brief Get executable memory allocator
     */
    std::shared_ptr<class memory_allocator> get_memory_allocator();
    
    // ============================================================================
    // Statistics
    // ============================================================================
    
    struct stats {
        uint64_t functions_compiled = 0;
        uint64_t baseline_compilations = 0;
        uint64_t optimized_compilations = 0;
        uint64_t osr_count = 0;
        uint64_t inlined_functions = 0;
        uint64_t compilation_time_ns = 0;
        uint64_t total_code_size = 0;
    };
    
    stats get_stats() const { return stats_; }
    void reset_stats() { stats_ = stats{}; }
    
private:
    compiler_config config_;
    bool enabled_ = true;
    stats stats_;
    
    std::unique_ptr<llvm_jit> llvm_jit_;
    std::unique_ptr<x86_64_backend> x86_64_backend_;
    std::unique_ptr<aarch64_backend> aarch64_backend_;
    
    std::unordered_map<uint32_t, compiled_function_ptr> compiled_cache_;
    std::unordered_map<uint32_t, uint64_t> execution_counts_;
    
    std::shared_ptr<class memory_allocator> memory_allocator_;
    
    compiled_function_ptr do_compile(module_ptr mod, uint32_t func_idx, 
                                     instance_ptr inst, tier t);
    
    void update_compilation_tier(uint32_t func_idx);
    bool should_optimize(uint32_t func_idx) const;
    
    architecture get_target_arch() const { return config_.target_arch; }
};

/**
 * @brief Memory allocator for executable code
 */
class memory_allocator {
public:
    memory_allocator() = default;
    virtual ~memory_allocator() = default;
    
    virtual void* allocate(size_t size, size_t alignment = 16) = 0;
    virtual void deallocate(void* ptr, size_t size) = 0;
    virtual bool is_executable() const = 0;
    virtual void make_executable(void* ptr, size_t size) = 0;
    virtual void make_writable(void* ptr, size_t size) = 0;
    virtual void make_readonly(void* ptr, size_t size) = 0;
    virtual void flush_icache(void* ptr, size_t size) = 0;
};

/**
 * @brief Platform-specific memory allocator
 */
class posix_memory_allocator : public memory_allocator {
public:
    posix_memory_allocator();
    void* allocate(size_t size, size_t alignment = 16) override;
    void deallocate(void* ptr, size_t size) override;
    bool is_executable() const override { return true; }
    void make_executable(void*, size_t) override {}
    void make_writable(void*, size_t) override {}
    void make_readonly(void*, size_t) override {}
    void flush_icache(void* ptr, size_t size) override;
    
private:
    std::vector<std::pair<void*, size_t>> allocations_;
};

/**
 * @brief Tier-up manager for adaptive compilation
 */
class tier_up_manager {
public:
    explicit tier_up_manager(compiler& comp) : compiler_(comp) {}
    
    void record_execution(uint32_t func_idx);
    bool should_tier_up(uint32_t func_idx) const;
    void perform_tier_up(uint32_t func_idx, instance_ptr inst);
    
private:
    compiler& compiler_;
    std::unordered_map<uint32_t, uint64_t> execution_counts_;
    std::unordered_set<uint32_t> pending_tier_up_;
};

} // namespace nexuscore::jit
