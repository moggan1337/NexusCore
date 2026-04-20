/**
 * @file compiler.cpp
 * @brief JIT compiler implementation
 */

#include "nexuscore/jit/compiler.hpp"
#include "nexuscore/utils/logger.hpp"
#include <chrono>

namespace nexuscore::jit {

// ============================================================================
// Compiler implementation
// ============================================================================

compiler::compiler(const compiler_config& config) : config_(config) {
    memory_allocator_ = std::make_shared<posix_memory_allocator>();
    
    // Initialize backends based on architecture
    switch (config_.target_arch) {
        case architecture::x86_64:
            x86_64_backend_ = std::make_unique<x86_64_backend>();
            break;
        case architecture::aarch64:
            aarch64_backend_ = std::make_unique<aarch64_backend>();
            break;
        default:
            LOG_WARN("Unknown architecture for JIT compilation");
            break;
    }
    
    // Initialize LLVM ORC if enabled
    if (config_.use_llvm_orc) {
        llvm_jit_ = std::make_unique<llvm_jit>(
            config_.jit_optimization_level,
            config_.llvm_triple
        );
    }
    
    LOG_INFO("JIT compiler initialized for " + 
            (config_.target_arch == architecture::x86_64 ? "x86_64" : "aarch64"));
}

compiler::~compiler() = default;

result<void> compiler::compile_module(module_ptr mod, instance_ptr inst) {
    if (!enabled_) {
        return {};
    }
    
    for (size_t i = 0; i < mod->function_bodies.size(); ++i) {
        auto result = compile_function(mod, static_cast<uint32_t>(i), inst);
        if (!result) {
            return std::unexpected("Failed to compile function " + 
                                  std::to_string(i) + ": " + result.error());
        }
    }
    
    stats_.functions_compiled = mod->function_bodies.size();
    return {};
}

result<compiled_function_ptr> compiler::compile_function(module_ptr mod,
                                                         uint32_t func_idx,
                                                         instance_ptr inst,
                                                         tier t) {
    if (!enabled_) {
        return std::unexpected("JIT compilation is disabled");
    }
    
    auto start = std::chrono::high_resolution_clock::now();
    
    // Check cache first
    if (auto cached = get_cached(func_idx)) {
        return cached;
    }
    
    // Do the actual compilation
    auto result = do_compile(mod, func_idx, inst, t);
    
    if (result) {
        auto end = std::chrono::high_resolution_clock::now();
        result->get()->compile_time_ns = 
            std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
        stats_.compilation_time_ns += result->get()->compile_time_ns;
    }
    
    return result;
}

result<compiled_function_ptr> compiler::compile_baseline(module_ptr mod,
                                                         uint32_t func_idx,
                                                         instance_ptr inst) {
    return compile_function(mod, func_idx, inst, tier::baseline);
}

result<compiled_function_ptr> compiler::compile_optimized(module_ptr mod,
                                                          uint32_t func_idx,
                                                          instance_ptr inst) {
    return compile_function(mod, func_idx, inst, tier::optimized);
}

compiled_function_ptr compiler::do_compile(module_ptr mod, uint32_t func_idx,
                                          instance_ptr inst, tier t) {
    if (func_idx >= mod->function_bodies.size()) {
        return nullptr;
    }
    
    const auto& body = mod->function_bodies[func_idx];
    const auto& type = mod->funcs[func_idx];
    
    // Use LLVM JIT if available
    if (llvm_jit_) {
        auto result = llvm_jit_->compile(body, type, mod, inst);
        if (result) {
            stats_.functions_compiled++;
            stats_.optimized_compilations++;
            compiled_cache_[func_idx] = *result;
            return *result;
        }
    }
    
    // Fall back to native backend
    result<compiled_function_ptr> result;
    
    switch (config_.target_arch) {
        case architecture::x86_64:
            if (x86_64_backend_) {
                result = x86_64_backend_->compile(body, type, mod, inst, t);
            }
            break;
        case architecture::aarch64:
            if (aarch64_backend_) {
                result = aarch64_backend_->compile(body, type, mod, inst, t);
            }
            break;
        default:
            break;
    }
    
    if (result) {
        stats_.functions_compiled++;
        if (t == tier::baseline) {
            stats_.baseline_compilations++;
        } else {
            stats_.optimized_compilations++;
        }
        compiled_cache_[func_idx] = *result;
    }
    
    return result.has_value() ? *result : nullptr;
}

result<void> compiler::perform_osr(instance_ptr, uint32_t func_idx, size_t) {
    auto cached = get_cached(func_idx);
    if (!cached) {
        return std::unexpected("Function not compiled yet");
    }
    
    if (cached->get()->compilation_tier == tier::optimized) {
        return {}; // Already optimized
    }
    
    // Perform tier-up compilation
    // This would involve replacing the current code with optimized code
    stats_.osr_count++;
    
    return {};
}

compiled_function_ptr compiler::get_cached(uint32_t func_idx) const {
    auto it = compiled_cache_.find(func_idx);
    if (it != compiled_cache_.end()) {
        return it->second;
    }
    return nullptr;
}

void compiler::invalidate_cache(uint32_t func_idx) {
    auto it = compiled_cache_.find(func_idx);
    if (it != compiled_cache_.end()) {
        // Free code memory
        if (it->second->code_ptr && memory_allocator_) {
            memory_allocator_->deallocate(
                it->second->code_ptr,
                it->second->code_size
            );
        }
        compiled_cache_.erase(it);
    }
}

void compiler::clear_cache() {
    for (auto& [idx, func] : compiled_cache_) {
        if (func->code_ptr && memory_allocator_) {
            memory_allocator_->deallocate(func->code_ptr, func->code_size);
        }
    }
    compiled_cache_.clear();
}

compiler::cache_stats compiler::get_cache_stats() const {
    cache_stats stats;
    stats.num_cached_functions = compiled_cache_.size();
    stats.total_code_size = 0;
    
    for (const auto& [idx, func] : compiled_cache_) {
        stats.total_code_size += func->code_size;
    }
    
    return stats;
}

void compiler::set_config(const compiler_config& config) {
    config_ = config;
}

void* compiler::alloc_code(size_t size) {
    if (!memory_allocator_) {
        return nullptr;
    }
    return memory_allocator_->allocate(size);
}

void compiler::free_code(void* ptr, size_t size) {
    if (memory_allocator_ && ptr) {
        memory_allocator_->deallocate(ptr, size);
    }
}

std::shared_ptr<memory_allocator> compiler::get_memory_allocator() {
    return memory_allocator_;
}

void compiler::update_compilation_tier(uint32_t func_idx) {
    auto it = execution_counts_.find(func_idx);
    if (it == execution_counts_.end()) {
        execution_counts_[func_idx] = 1;
    } else {
        it->second++;
    }
}

bool compiler::should_optimize(uint32_t func_idx) const {
    auto it = execution_counts_.find(func_idx);
    if (it == execution_counts_.end()) {
        return false;
    }
    return it->second >= config_.threshold_for_optimized;
}

// ============================================================================
// Memory allocator implementation
// ============================================================================

posix_memory_allocator::posix_memory_allocator() {
#if defined(__linux__)
    // On Linux, we use mmap with PROT_EXEC
#elif defined(__APPLE__)
    // On macOS, we need to use a different approach for JIT
#endif
}

void* posix_memory_allocator::allocate(size_t size, size_t alignment) {
    void* ptr = nullptr;
    
#if defined(__linux__) || defined(__APPLE__)
    // Use mmap for executable memory allocation
    ptr = mmap(nullptr, size + alignment, 
                PROT_READ | PROT_WRITE | PROT_EXEC,
                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    
    if (ptr == MAP_FAILED) {
        return nullptr;
    }
    
    // Align the pointer if needed
    uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
    uintptr_t aligned = (addr + alignment - 1) & ~(alignment - 1);
    
    if (aligned != addr) {
        // Store original address for deallocation
        allocations_.push_back({ptr, size + alignment});
        ptr = reinterpret_cast<void*>(aligned);
    }
#endif
    
    return ptr;
}

void posix_memory_allocator::deallocate(void* ptr, size_t size) {
    if (!ptr) return;
    
#if defined(__linux__) || defined(__APPLE__)
    munmap(ptr, size);
#endif
}

void posix_memory_allocator::flush_icache(void* ptr, size_t size) {
#if defined(__x86_64__) || defined(__aarch64__)
    // x86/x86_64 and ARM don't need I-cache flushing for self-modifying code
    // because they have unified caches or are write-through
#elif defined(__APPLE__) && defined(__arm64__)
    // ARM on Apple Silicon needs explicit cache flush
    sys_icache_invalidate(ptr, size);
#elif defined(__linux__) && defined(__aarch64__)
    __builtin___clear_cache(reinterpret_cast<char*>(ptr), 
                           reinterpret_cast<char*>(ptr) + size);
#endif
}

// ============================================================================
// Tier-up manager implementation
// ============================================================================

void tier_up_manager::record_execution(uint32_t func_idx) {
    execution_counts_[func_idx]++;
}

bool tier_up_manager::should_tier_up(uint32_t func_idx) const {
    auto it = execution_counts_.find(func_idx);
    if (it == execution_counts_.end()) {
        return false;
    }
    
    // Check if already pending
    if (pending_tier_up_.count(func_idx)) {
        return false;
    }
    
    // Use heuristics to decide when to tier up
    return it->second >= 1000; // Simple threshold
}

void tier_up_manager::perform_tier_up(uint32_t func_idx, instance_ptr inst) {
    pending_tier_up_.insert(func_idx);
    compiler_.compile_optimized(nullptr, func_idx, inst);
    pending_tier_up_.erase(func_idx);
}

} // namespace nexuscore::jit
