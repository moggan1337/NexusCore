#pragma once

/**
 * @file instance.hpp
 * @brief WebAssembly module instance
 */

#include "module.hpp"
#include "value.hpp"
#include "memory/linear_memory.hpp"
#include <vector>
#include <string>
#include <unordered_map>
#include <functional>
#include <memory>

namespace nexuscore {

// Forward declarations
class store;
class nexuscore;

/**
 * @brief Function instance
 * 
 * Represents an instantiated function, either from a module
 * or an imported host function.
 */
struct func_inst {
    uint32_t type_idx;
    func_type type;
    std::variant<
        std::monostate,           // Native function
        uint32_t,                 // Module function index
        std::function<result(const std::vector<value>&)> // Host function
    > code;
    
    bool is_host_function() const {
        return std::holds_alternative<std::function<result(const std::vector<value>&)>>(code);
    }
    
    bool is_module_function() const {
        return std::holds_alternative<uint32_t>(code);
    }
    
    result call(const std::vector<value>& args) {
        if (auto* host_fn = std::get_if<std::function<result(const std::vector<value>&)>>(&code)) {
            return (*host_fn)(args);
        }
        return result{};
    }
    
    uint32_t get_module_func_idx() const {
        if (auto* idx = std::get_if<uint32_t>(&code)) {
            return *idx;
        }
        return 0;
    }
};

using func_inst_ptr = std::shared_ptr<func_inst>;

/**
 * @brief Table instance
 */
struct table_inst {
    limits limits_;
    val_type elem_type;
    std::vector<std::variant<std::monostate, uint32_t, void*>> elem;
    
    bool is_shared() const { return limits_.max.has_value(); }
    
    std::variant<uint32_t, void*>& get(size_t idx) {
        return elem[idx];
    }
    
    const std::variant<uint32_t, void*>& get(size_t idx) const {
        return elem[idx];
    }
};

using table_inst_ptr = std::shared_ptr<table_inst>;

/**
 * @brief Memory instance
 */
struct mem_inst {
    limits limits_;
    std::vector<uint8_t> data;
    
    size_t size() const { return data.size(); }
    size_t size_pages() const { return data.size() / NEXUSCORE_PAGE_SIZE; }
    
    uint8_t* data_ptr() { return data.data(); }
    const uint8_t* data_ptr() const { return data.data(); }
    
    span<uint8_t> get_span() { return span<uint8_t>(data); }
    span<const uint8_t> get_span() const { return span<const uint8_t>(data); }
};

using mem_inst_ptr = std::shared_ptr<mem_inst>;

/**
 * @brief Global instance
 */
struct global_inst {
    val_type type;
    value value_;
    bool mut;
};

using global_inst_ptr = std::shared_ptr<global_inst>;

/**
 * @brief Element instance
 */
struct elem_inst {
    val_type elem_type;
    std::vector<std::variant<std::monostate, uint32_t, void*>> elem;
};

using elem_inst_ptr = std::shared_ptr<elem_inst>;

/**
 * @brief Tag instance for exception handling
 */
struct tag_inst {
    uint8_t attribute;
    func_type type;
};

using tag_inst_ptr = std::shared_ptr<tag_inst>;

/**
 * @brief Module instance
 * 
 * Represents an instantiated WebAssembly module with all its
 * runtime state including functions, memory, tables, and globals.
 */
class instance : public std::enable_shared_from_this<instance> {
public:
    instance() = default;
    
    explicit instance(module_ptr mod) 
        : module_(mod) {}
    
    // Module reference
    module_ptr module() const { return module_.lock(); }
    void set_module(module_ptr mod) { module_ = mod; }
    
    // Function instances
    const std::vector<func_inst_ptr>& funcs() const { return funcs_; }
    std::vector<func_inst_ptr>& funcs() { return funcs_; }
    void add_func(func_inst_ptr func) { funcs_.push_back(func); }
    func_inst_ptr get_func(uint32_t idx) const { return funcs_[idx]; }
    
    // Table instances
    const std::vector<table_inst_ptr>& tables() const { return tables_; }
    std::vector<table_inst_ptr>& tables() { return tables_; }
    void add_table(table_inst_ptr table) { tables_.push_back(table); }
    table_inst_ptr get_table(uint32_t idx) const { return tables_[idx]; }
    
    // Memory instances
    const std::vector<mem_inst_ptr>& mems() const { return mems_; }
    std::vector<mem_inst_ptr>& mems() { return mems_; }
    void add_mem(mem_inst_ptr mem) { mems_.push_back(mem); }
    mem_inst_ptr get_mem(uint32_t idx = 0) const { return mems_[idx]; }
    
    // Global instances
    const std::vector<global_inst_ptr>& globals() const { return globals_; }
    std::vector<global_inst_ptr>& globals() { return globals_; }
    void add_global(global_inst_ptr global) { globals_.push_back(global); }
    global_inst_ptr get_global(uint32_t idx) const { return globals_[idx]; }
    
    // Element instances
    const std::vector<elem_inst_ptr>& elems() const { return elems_; }
    std::vector<elem_inst_ptr>& elems() { return elems_; }
    void add_elem(elem_inst_ptr elem) { elems_.push_back(elem); }
    elem_inst_ptr get_elem(uint32_t idx) const { return elems_[idx]; }
    
    // Tag instances
    const std::vector<tag_inst_ptr>& tags() const { return tags_; }
    std::vector<tag_inst_ptr>& tags() { return tags_; }
    void add_tag(tag_inst_ptr tag) { tags_.push_back(tag); }
    
    // Exports
    const std::unordered_map<std::string, std::variant<func_inst_ptr, table_inst_ptr, 
                                                        mem_inst_ptr, global_inst_ptr>>& 
    exports() const { return exports_; }
    
    void add_export(const std::string& name, func_inst_ptr func) {
        exports_[name] = func;
    }
    void add_export(const std::string& name, table_inst_ptr table) {
        exports_[name] = table;
    }
    void add_export(const std::string& name, mem_inst_ptr mem) {
        exports_[name] = mem;
    }
    void add_export(const std::string& name, global_inst_ptr global) {
        exports_[name] = global;
    }
    
    std::variant<func_inst_ptr, table_inst_ptr, mem_inst_ptr, global_inst_ptr>
    get_export(const std::string& name) const {
        auto it = exports_.find(name);
        if (it != exports_.end()) {
            return it->second;
        }
        return nullptr;
    }
    
    func_inst_ptr get_export_function(const std::string& name) const {
        auto exp = get_export(name);
        if (auto* func = std::get_if<func_inst_ptr>(&exp)) {
            return *func;
        }
        return nullptr;
    }
    
    table_inst_ptr get_export_table(const std::string& name) const {
        auto exp = get_export(name);
        if (auto* table = std::get_if<table_inst_ptr>(&exp)) {
            return *table;
        }
        return nullptr;
    }
    
    mem_inst_ptr get_export_memory(const std::string& name) const {
        auto exp = get_export(name);
        if (auto* mem = std::get_if<mem_inst_ptr>(&exp)) {
            return *mem;
        }
        return nullptr;
    }
    
    global_inst_ptr get_export_global(const std::string& name) const {
        auto exp = get_export(name);
        if (auto* global = std::get_if<global_inst_ptr>(&exp)) {
            return *global;
        }
        return nullptr;
    }
    
    // Memory helpers
    uint8_t* memory_data() {
        if (mems_.empty()) return nullptr;
        return mems_[0]->data_ptr();
    }
    
    size_t memory_size() const {
        if (mems_.empty()) return 0;
        return mems_[0]->size();
    }
    
    // Thread ID for multi-threading
    uint32_t thread_id() const { return thread_id_; }
    void set_thread_id(uint32_t id) { thread_id_ = id; }
    
private:
    module_weak_ptr module_;
    std::vector<func_inst_ptr> funcs_;
    std::vector<table_inst_ptr> tables_;
    std::vector<mem_inst_ptr> mems_;
    std::vector<global_inst_ptr> globals_;
    std::vector<elem_inst_ptr> elems_;
    std::vector<tag_inst_ptr> tags_;
    std::unordered_map<std::string, std::variant<func_inst_ptr, table_inst_ptr, 
                                                  mem_inst_ptr, global_inst_ptr>> exports_;
    uint32_t thread_id_ = 0;
};

using instance_ptr = std::shared_ptr<instance>;

} // namespace nexuscore
