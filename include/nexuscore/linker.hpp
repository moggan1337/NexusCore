#pragma once

/**
 * @file linker.hpp
 * @brief WebAssembly module linking
 */

#include "instance.hpp"
#include "module.hpp"
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>

namespace nexuscore {

/**
 * @brief Linker for WebAssembly modules
 * 
 * Handles the linking of module imports to host functions and
 * the instantiation of modules with resolved dependencies.
 */
class linker {
public:
    /**
     * @brief Import resolver function type
     * 
     * Called when the linker encounters an import that needs resolution.
     * Returns the external value to satisfy the import, or nullptr on failure.
     */
    using import_resolver = std::function<result(
        const std::string& module_name,
        const std::string& field_name,
        const std::variant<func_type, table_type_ext, memory_type_ext, global_type_ext>& type
    )>;
    
    linker() = default;
    
    /**
     * @brief Set the import resolver
     */
    void set_import_resolver(import_resolver resolver) {
        resolver_ = std::move(resolver);
    }
    
    /**
     * @brief Register a host function for import resolution
     */
    template<typename F>
    void register_host_function(const std::string& module, const std::string& name,
                                const func_type& type, F&& func) {
        host_functions_[{module, name}] = [func, type](
            const std::string&, const std::string&,
            const std::variant<func_type, table_type_ext, memory_type_ext, global_type_ext>&
        ) -> result {
            auto func_inst_ptr = std::make_shared<func_inst>();
            func_inst_ptr->type = type;
            func_inst_ptr->code = [func](const std::vector<value>& args) -> result {
                // Call the host function (simplified)
                // In reality, we'd need proper type handling here
                return result{};
            };
            return result{std::vector<value>{}};
        };
    }
    
    /**
     * @brief Register a host table
     */
    void register_host_table(const std::string& module, const std::string& name,
                            const table_type_ext& type, table_inst_ptr table) {
        host_tables_[{module, name}] = table;
    }
    
    /**
     * @brief Register a host memory
     */
    void register_host_memory(const std::string& module, const std::string& name,
                             const memory_type_ext& type, mem_inst_ptr mem) {
        host_memories_[{module, name}] = mem;
    }
    
    /**
     * @brief Register a host global
     */
    void register_host_global(const std::string& module, const std::string& name,
                             const global_type_ext& type, global_inst_ptr global) {
        host_globals_[{module, name}] = global;
    }
    
    /**
     * @brief Instantiate a module with resolved imports
     */
    result<instance_ptr> instantiate(store& store, module_ptr mod);
    
    /**
     * @brief Instantiate with external linker
     */
    result<instance_ptr> instantiate(store& store, module_ptr mod, 
                                      import_resolver resolver);
    
    /**
     * @brief Link multiple modules together
     */
    result<instance_ptr> link_modules(store& store, 
                                      const std::vector<module_ptr>& modules);
    
    /**
     * @brief Validate module dependencies
     */
    result<void> validate_dependencies(const module_ptr& mod);
    
    /**
     * @brief Get unresolved imports for a module
     */
    std::vector<std::tuple<std::string, std::string, func_type>> 
    get_unresolved_imports(const module_ptr& mod) const;
    
private:
    import_resolver resolver_;
    std::unordered_map<std::pair<std::string, std::string>, 
                        std::function<result(
                            const std::string&, const std::string&,
                            const std::variant<func_type, table_type_ext, 
                                             memory_type_ext, global_type_ext>&)>,
                        pair_hash> host_functions_;
    std::unordered_map<std::pair<std::string, std::string>, table_inst_ptr, pair_hash> host_tables_;
    std::unordered_map<std::pair<std::string, std::string>, mem_inst_ptr, pair_hash> host_memories_;
    std::unordered_map<std::pair<std::string, std::string>, global_inst_ptr, pair_hash> host_globals_;
    
    struct pair_hash {
        size_t operator()(const std::pair<std::string, std::string>& p) const {
            size_t h1 = std::hash<std::string>{}(p.first);
            size_t h2 = std::hash<std::string>{}(p.second);
            return h1 ^ (h2 << 1);
        }
    };
    
    result<func_inst_ptr> resolve_function(store& store, const import_desc& import);
    result<table_inst_ptr> resolve_table(store& store, const import_desc& import);
    result<mem_inst_ptr> resolve_memory(store& store, const import_desc& import);
    result<global_inst_ptr> resolve_global(store& store, const import_desc& import);
    
    void initialize_globals(instance_ptr inst);
    void initialize_memory(instance_ptr inst);
    void initialize_tables(instance_ptr inst);
    void initialize_elements(instance_ptr inst);
    void initialize_data(instance_ptr inst);
};

/**
 * @brief Default import resolver that checks registered host values
 */
inline result linker::import_resolver::operator()(
    const std::string& module_name,
    const std::string& field_name,
    const std::variant<func_type, table_type_ext, memory_type_ext, global_type_ext>& type
) const {
    return result{"Import not resolved"};
}

} // namespace nexuscore
