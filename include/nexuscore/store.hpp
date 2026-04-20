#pragma once

/**
 * @file store.hpp
 * @brief WebAssembly store - the runtime context
 */

#include "instance.hpp"
#include "module.hpp"
#include <vector>
#include <memory>
#include <unordered_map>
#include <functional>

namespace nexuscore {

/**
 * @brief WebAssembly Store
 * 
 * The store is the container for all runtime state in WebAssembly.
 * It holds all instantiated modules, host functions, and shared resources.
 * 
 * According to the WebAssembly spec, the store contains:
 * - Function instances
 * - Table instances
 * - Memory instances
 * - Global instances
 * - Element instances
 */
class store {
public:
    store() = default;
    
    // ============================================================================
    // Function management
    // ============================================================================
    
    /**
     * @brief Add a function to the store
     * @return Index of the added function in the store's function list
     */
    uint32_t add_func(func_inst_ptr func) {
        uint32_t idx = static_cast<uint32_t>(funcs_.size());
        funcs_.push_back(func);
        return idx;
    }
    
    /**
     * @brief Get a function by index
     */
    func_inst_ptr get_func(uint32_t idx) const {
        if (idx >= funcs_.size()) return nullptr;
        return funcs_[idx];
    }
    
    /**
     * @brief Get all functions
     */
    const std::vector<func_inst_ptr>& funcs() const { return funcs_; }
    
    /**
     * @brief Add a host function
     */
    template<typename F>
    uint32_t add_host_func(func_type type, F&& func) {
        auto func_inst_ptr = std::make_shared<func_inst>();
        func_inst_ptr->type = type;
        func_inst_ptr->code = [func](const std::vector<value>& args) -> result {
            // Simplified - actual implementation would call the function
            return result{};
        };
        return add_func(func_inst_ptr);
    }
    
    // ============================================================================
    // Table management
    // ============================================================================
    
    /**
     * @brief Add a table to the store
     * @return Index of the added table
     */
    uint32_t add_table(table_inst_ptr table) {
        uint32_t idx = static_cast<uint32_t>(tables_.size());
        tables_.push_back(table);
        return idx;
    }
    
    /**
     * @brief Get a table by index
     */
    table_inst_ptr get_table(uint32_t idx) const {
        if (idx >= tables_.size()) return nullptr;
        return tables_[idx];
    }
    
    /**
     * @brief Get all tables
     */
    const std::vector<table_inst_ptr>& tables() const { return tables_; }
    
    // ============================================================================
    // Memory management
    // ============================================================================
    
    /**
     * @brief Add a memory to the store
     * @return Index of the added memory
     */
    uint32_t add_mem(mem_inst_ptr mem) {
        uint32_t idx = static_cast<uint32_t>(mems_.size());
        mems_.push_back(mem);
        return idx;
    }
    
    /**
     * @brief Get a memory by index
     */
    mem_inst_ptr get_mem(uint32_t idx) const {
        if (idx >= mems_.size()) return nullptr;
        return mems_[idx];
    }
    
    /**
     * @brief Get all memories
     */
    const std::vector<mem_inst_ptr>& mems() const { return mems_; }
    
    // ============================================================================
    // Global management
    // ============================================================================
    
    /**
     * @brief Add a global to the store
     * @return Index of the added global
     */
    uint32_t add_global(global_inst_ptr global) {
        uint32_t idx = static_cast<uint32_t>(globals_.size());
        globals_.push_back(global);
        return idx;
    }
    
    /**
     * @brief Get a global by index
     */
    global_inst_ptr get_global(uint32_t idx) const {
        if (idx >= globals_.size()) return nullptr;
        return globals_[idx];
    }
    
    /**
     * @brief Get all globals
     */
    const std::vector<global_inst_ptr>& globals() const { return globals_; }
    
    // ============================================================================
    // Element management
    // ============================================================================
    
    /**
     * @brief Add an element to the store
     */
    uint32_t add_elem(elem_inst_ptr elem) {
        uint32_t idx = static_cast<uint32_t>(elems_.size());
        elems_.push_back(elem);
        return idx;
    }
    
    elem_inst_ptr get_elem(uint32_t idx) const {
        if (idx >= elems_.size()) return nullptr;
        return elems_[idx];
    }
    
    const std::vector<elem_inst_ptr>& elems() const { return elems_; }
    
    // ============================================================================
    // Module instances
    // ============================================================================
    
    /**
     * @brief Add a module instance
     */
    uint32_t add_module_instance(instance_ptr inst) {
        uint32_t idx = static_cast<uint32_t>(module_instances_.size());
        module_instances_.push_back(inst);
        return idx;
    }
    
    instance_ptr get_module_instance(uint32_t idx) const {
        if (idx >= module_instances_.size()) return nullptr;
        return module_instances_[idx];
    }
    
    const std::vector<instance_ptr>& module_instances() const { return module_instances_; }
    
    // ============================================================================
    // Statistics
    // ============================================================================
    
    struct stats {
        size_t num_functions = 0;
        size_t num_tables = 0;
        size_t num_memories = 0;
        size_t num_globals = 0;
        size_t num_elements = 0;
        size_t num_module_instances = 0;
        size_t total_memory_bytes = 0;
    };
    
    stats get_stats() const {
        stats s;
        s.num_functions = funcs_.size();
        s.num_tables = tables_.size();
        s.num_memories = mems_.size();
        s.num_globals = globals_.size();
        s.num_elements = elems_.size();
        s.num_module_instances = module_instances_.size();
        for (const auto& mem : mems_) {
            s.total_memory_bytes += mem->size();
        }
        return s;
    }
    
    // ============================================================================
    // Memory allocation
    // ============================================================================
    
    /**
     * @brief Allocate memory for a new module instance
     */
    mem_inst_ptr alloc_memory(uint32_t initial_pages, uint32_t max_pages) {
        auto mem = std::make_shared<mem_inst>();
        limits lim;
        lim.min = initial_pages;
        lim.max = max_pages;
        mem->limits_ = lim;
        mem->data.resize(initial_pages * NEXUSCORE_PAGE_SIZE, 0);
        return mem;
    }
    
    /**
     * @brief Allocate a table
     */
    table_inst_ptr alloc_table(const table_type_ext& type) {
        auto table = std::make_shared<table_inst>();
        table->limits_ = type.limits_;
        table->elem_type = type.elem_type;
        table->elem.resize(type.limits_.min, std::monostate{});
        return table;
    }
    
    // ============================================================================
    // Control
    // ============================================================================
    
    /**
     * @brief Clear all state
     */
    void reset() {
        funcs_.clear();
        tables_.clear();
        mems_.clear();
        globals_.clear();
        elems_.clear();
        module_instances_.clear();
    }
    
private:
    std::vector<func_inst_ptr> funcs_;
    std::vector<table_inst_ptr> tables_;
    std::vector<mem_inst_ptr> mems_;
    std::vector<global_inst_ptr> globals_;
    std::vector<elem_inst_ptr> elems_;
    std::vector<instance_ptr> module_instances_;
};

/**
 * @brief Store pointer type
 */
using store_ptr = std::shared_ptr<store>;

} // namespace nexuscore
