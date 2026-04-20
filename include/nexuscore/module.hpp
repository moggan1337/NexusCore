#pragma once

/**
 * @file module.hpp
 * @brief WebAssembly module representation
 */

#include "types.hpp"
#include "func_type.hpp"
#include <memory>
#include <string>
#include <vector>

namespace nexuscore {

// Forward declarations
class instance;
using instance_ptr = std::shared_ptr<instance>;

/**
 * @brief WebAssembly Module
 * 
 * Represents a parsed WebAssembly binary module with all its sections.
 * A module is the unit of compilation and instantiation in WebAssembly.
 */
struct module {
    // Magic number and version
    static constexpr uint32_t MAGIC = 0x6D736100; // "\0asm"
    static constexpr uint32_t CURRENT_VERSION = 1;
    
    uint32_t version = 0;
    
    // Custom name section (for debugging)
    std::string name;
    std::unordered_map<uint32_t, std::string> func_names;
    std::unordered_map<uint32_t, std::string> local_names;
    std::unordered_map<uint32_t, std::string> global_names;
    std::unordered_map<uint32_t, std::string> table_names;
    std::unordered_map<uint32_t, std::string> memory_names;
    std::unordered_map<uint32_t, std::string> elem_names;
    std::unordered_map<uint32_t, std::string> data_names;
    
    // Section data
    std::vector<func_type> types;
    std::vector<import_desc> imports;
    std::vector<func_type> funcs; // Type indices for functions
    std::vector<table_type_ext> tables;
    std::vector<memory_type_ext> memories;
    std::vector<global_type_ext> globals;
    std::vector<export_desc> exports;
    std::vector<data_segment> datas;
    std::vector<elem_segment> elems;
    std::vector<func_body> function_bodies;
    std::vector<block_type> start_function;
    std::vector<tag_type> tags;
    
    // Validation state
    bool validated = false;
    std::string validation_error;
    
    // Cached computed values
    uint32_t num_func_imports = 0;
    uint32_t num_table_imports = 0;
    uint32_t num_mem_imports = 0;
    uint32_t num_global_imports = 0;
    
    module() = default;
    
    /**
     * @brief Get the number of defined functions (excluding imports)
     */
    uint32_t num_defined_functions() const {
        return static_cast<uint32_t>(funcs.size()) - num_func_imports;
    }
    
    /**
     * @brief Get the number of defined tables
     */
    uint32_t num_defined_tables() const {
        return static_cast<uint32_t>(tables.size()) - num_table_imports;
    }
    
    /**
     * @brief Get the number of defined memories
     */
    uint32_t num_defined_memories() const {
        return static_cast<uint32_t>(memories.size()) - num_mem_imports;
    }
    
    /**
     * @brief Get the number of defined globals
     */
    uint32_t num_defined_globals() const {
        return static_cast<uint32_t>(globals.size()) - num_global_imports;
    }
    
    /**
     * @brief Get function type by index
     */
    const func_type& get_func_type(type_idx idx) const {
        return types[idx];
    }
    
    /**
     * @brief Get function body by index (local function index)
     */
    const func_body& get_function_body(uint32_t func_idx) const {
        return function_bodies[func_idx - num_func_imports];
    }
    
    /**
     * @brief Get export by name
     */
    std::optional<export_desc> get_export(const std::string& name) const {
        for (const auto& exp : exports) {
            if (exp.name == name) {
                return exp;
            }
        }
        return std::nullopt;
    }
    
    /**
     * @brief Get import by module and name
     */
    std::optional<import_desc> get_import(const std::string& module, 
                                          const std::string& name) const {
        for (const auto& imp : imports) {
            if (std::get<std::string>(imp.module) == module && 
                std::get<std::string>(imp.name) == name) {
                return imp;
            }
        }
        return std::nullopt;
    }
    
    /**
     * @brief Check if module has start function
     */
    bool has_start() const {
        return !start_function.empty();
    }
    
    /**
     * @brief Get start function index
     */
    uint32_t start() const {
        return start_function[0].result_type.has_value() ? 
               static_cast<uint32_t>(-1) : 0;
    }
    
    /**
     * @brief Get total memory size in bytes
     */
    size_t get_memory_size() const {
        if (memories.empty()) return 0;
        return memories[0].limits_.min * NEXUSCORE_PAGE_SIZE;
    }
    
    /**
     * @brief Get maximum memory size in bytes
     */
    size_t get_max_memory_size() const {
        if (memories.empty()) return 0;
        if (memories[0].limits_.max) {
            return *memories[0].limits_.max * NEXUSCORE_PAGE_SIZE;
        }
        return NEXUSCORE_MAX_MEMORY_SIZE;
    }
    
    /**
     * @brief Check if module uses SIMD
     */
    bool uses_simd() const {
        // This would be set during validation by checking for SIMD instructions
        return false;
    }
    
    /**
     * @brief Check if module uses threads
     */
    bool uses_threads() const {
        // Check for shared memory or atomic instructions
        return false;
    }
    
    /**
     * @brief Check if module uses GC
     */
    bool uses_gc() const {
        // Check for GC instructions
        return false;
    }
    
    /**
     * @brief Check if module uses exceptions
     */
    bool uses_exceptions() const {
        // Check for try/catch/throw instructions
        return false;
    }
    
    /**
     * @brief Check if module uses reference types
     */
    bool uses_reference_types() const {
        // Check for funcref/externref usage
        return false;
    }
};

using module_ptr = std::shared_ptr<module>;
using module_weak_ptr = std::weak_ptr<module>;

/**
 * @brief Module builder for constructing modules programmatically
 */
class module_builder {
public:
    module_builder() : module_(std::make_shared<module>()) {}
    
    module_ptr build() { return module_; }
    
    // Type section
    type_idx add_type(const func_type& type) {
        module_->types.push_back(type);
        return static_cast<type_idx>(module_->types.size() - 1);
    }
    
    // Function section
    uint32_t add_function(type_idx type_idx) {
        module_->funcs.push_back(module_->types[type_idx]);
        return static_cast<uint32_t>(module_->funcs.size() - 1);
    }
    
    // Table section
    table_idx add_table(const table_type_ext& table) {
        module_->tables.push_back(table);
        return static_cast<table_idx>(module_->tables.size() - 1);
    }
    
    // Memory section
    mem_idx add_memory(const memory_type_ext& memory) {
        module_->memories.push_back(memory);
        return static_cast<mem_idx>(module_->memories.size() - 1);
    }
    
    // Global section
    global_idx add_global(const global_type_ext& global) {
        module_->globals.push_back(global);
        return static_cast<global_idx>(module_->globals.size() - 1);
    }
    
    // Element section
    elem_idx add_elem(const elem_segment& elem) {
        module_->elems.push_back(elem);
        return static_cast<elem_idx>(module_->elems.size() - 1);
    }
    
    // Data section
    data_idx add_data(const data_segment& data) {
        module_->datas.push_back(data);
        return static_cast<data_idx>(module_->datas.size() - 1);
    }
    
    // Export section
    void add_export(const std::string& name, uint32_t kind, uint32_t index) {
        export_desc exp;
        exp.name = name;
        switch (kind) {
            case 0: exp.desc = index; break; // function
            case 1: exp.desc = index; break; // table
            case 2: exp.desc = index; break; // memory
            case 3: exp.desc = index; break; // global
        }
        module_->exports.push_back(exp);
    }
    
    // Function body
    void add_function_body(uint32_t func_idx, const func_body& body) {
        module_->function_bodies.push_back(body);
    }
    
    // Start section
    void set_start(uint32_t func_idx) {
        module_->start_function.push_back(block_type{});
    }
    
    // Import section
    void add_import(const std::string& module_name, const std::string& name,
                   const import_desc& import) {
        module_->imports.push_back(import);
        // Update import counts
        std::visit([this](auto&& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, func_type>) {
                module_->num_func_imports++;
            } else if constexpr (std::is_same_v<T, table_type_ext>) {
                module_->num_table_imports++;
            } else if constexpr (std::is_same_v<T, memory_type_ext>) {
                module_->num_mem_imports++;
            } else if constexpr (std::is_same_v<T, global_type_ext>) {
                module_->num_global_imports++;
            }
        }, import.desc);
    }
    
private:
    module_ptr module_;
};

} // namespace nexuscore
