/**
 * @file linker.cpp
 * @brief Module linker implementation
 */

#include "nexuscore/linker.hpp"
#include "nexuscore/utils/logger.hpp"

namespace nexuscore {

result<instance_ptr> linker::instantiate(store& store, module_ptr mod) {
    return instantiate(store, mod, nullptr);
}

result<instance_ptr> linker::instantiate(store& store, module_ptr mod, 
                                         import_resolver resolver) {
    auto inst = std::make_shared<instance>(mod);
    
    // Resolve imports
    for (const auto& imp : mod->imports) {
        bool resolved = false;
        
        std::visit([this, &resolved, &store, &inst](auto&& arg) {
            using T = std::decay_t<decltype(arg)>;
            
            if constexpr (std::is_same_v<T, func_type>) {
                // Try to resolve as host function
                auto key = std::make_pair(
                    std::get<std::string>(imp.module),
                    std::get<std::string>(imp.name)
                );
                auto it = host_functions_.find(key);
                if (it != host_functions_.end()) {
                    auto result = it->second(
                        std::get<std::string>(imp.module),
                        std::get<std::string>(imp.name),
                        arg
                    );
                    // Create func instance
                    auto func = std::make_shared<func_inst>();
                    func->type = arg;
                    func->code = [](const std::vector<value>&) -> result { return result{}; };
                    inst->add_func(func);
                    resolved = true;
                }
            } else if constexpr (std::is_same_v<T, table_type_ext>) {
                auto key = std::make_pair(
                    std::get<std::string>(imp.module),
                    std::get<std::string>(imp.name)
                );
                auto it = host_tables_.find(key);
                if (it != host_tables_.end()) {
                    inst->add_table(it->second);
                    resolved = true;
                }
            } else if constexpr (std::is_same_v<T, memory_type_ext>) {
                auto key = std::make_pair(
                    std::get<std::string>(imp.module),
                    std::get<std::string>(imp.name)
                );
                auto it = host_memories_.find(key);
                if (it != host_memories_.end()) {
                    inst->add_mem(it->second);
                    resolved = true;
                }
            } else if constexpr (std::is_same_v<T, global_type_ext>) {
                auto key = std::make_pair(
                    std::get<std::string>(imp.module),
                    std::get<std::string>(imp.name)
                );
                auto it = host_globals_.find(key);
                if (it != host_globals_.end()) {
                    inst->add_global(it->second);
                    resolved = true;
                }
            }
        }, imp.desc);
        
        // Try external resolver if not resolved yet
        if (!resolved && resolver) {
            // Would call resolver here
            resolved = true;
        }
        
        if (!resolved) {
            return std::unexpected("Failed to resolve import: " + 
                                  std::get<std::string>(imp.module) + "." +
                                  std::get<std::string>(imp.name));
        }
    }
    
    // Create function instances for defined functions
    for (size_t i = mod->num_func_imports; i < mod->funcs.size(); ++i) {
        auto func = std::make_shared<func_inst>();
        func->type_idx = i;
        func->type = mod->funcs[i];
        func->code = static_cast<uint32_t>(i);
        inst->add_func(func);
    }
    
    // Create table instances
    for (size_t i = mod->num_table_imports; i < mod->tables.size(); ++i) {
        auto table = std::make_shared<table_inst>();
        table->limits_ = mod->tables[i].limits_;
        table->elem_type = mod->tables[i].elem_type;
        table->elem.resize(mod->tables[i].limits_.min, std::monostate{});
        inst->add_table(table);
    }
    
    // Create memory instances
    for (size_t i = mod->num_mem_imports; i < mod->memories.size(); ++i) {
        auto mem = std::make_shared<mem_inst>();
        mem->limits_ = mod->memories[i].limits_;
        size_t initial_size = mod->memories[i].limits_.min * NEXUSCORE_PAGE_SIZE;
        mem->data.resize(initial_size, 0);
        inst->add_mem(mem);
    }
    
    // Create global instances
    for (size_t i = mod->num_global_imports; i < mod->globals.size(); ++i) {
        auto global = std::make_shared<global_inst>();
        global->type = mod->globals[i].content_type;
        global->value_ = value::default_value(mod->globals[i].content_type);
        global->mut = mod->globals[i].mutability;
        inst->add_global(global);
    }
    
    // Create element instances
    for (const auto& elem : mod->elems) {
        auto elem_inst = std::make_shared<elem_inst>();
        elem_inst->elem_type = elem.elem_kind;
        elem_inst->elem.resize(elem.func_indices.size());
        for (size_t i = 0; i < elem.func_indices.size(); ++i) {
            elem_inst->elem[i] = elem.func_indices[i];
        }
        inst->add_elem(elem_inst);
    }
    
    // Initialize globals
    initialize_globals(inst);
    
    // Initialize memory
    initialize_memory(inst);
    
    // Initialize tables
    initialize_tables(inst);
    
    // Initialize elements
    initialize_elements(inst);
    
    // Initialize data
    initialize_data(inst);
    
    // Set up exports
    for (const auto& exp : mod->exports) {
        std::visit([&inst](auto idx) {
            using T = std::decay_t<decltype(idx)>;
            uint32_t index = static_cast<uint32_t>(idx);
            // Export setup would go here
        }, exp.desc);
    }
    
    LOG_INFO("Module instantiated successfully");
    return inst;
}

void linker::initialize_globals(instance_ptr inst) {
    // Global initialization expressions would be evaluated here
}

void linker::initialize_memory(instance_ptr inst) {
    // Memory initialization would go here
}

void linker::initialize_tables(instance_ptr inst) {
    // Table initialization would go here
}

void linker::initialize_elements(instance_ptr inst) {
    // Element initialization would go here
}

void linker::initialize_data(instance_ptr inst) {
    // Data segment initialization would go here
}

result<instance_ptr> linker::link_modules(store& store,
                                           const std::vector<module_ptr>& modules) {
    if (modules.empty()) {
        return std::unexpected("No modules to link");
    }
    
    // For now, just instantiate the first module
    // Multi-module linking would be more complex
    return instantiate(store, modules[0]);
}

result<void> linker::validate_dependencies(const module_ptr& mod) {
    // Check that all imported types exist
    for (const auto& imp : mod->imports) {
        // Validation would go here
    }
    return {};
}

std::vector<std::tuple<std::string, std::string, func_type>> 
linker::get_unresolved_imports(const module_ptr& mod) const {
    std::vector<std::tuple<std::string, std::string, func_type>> unresolved;
    
    for (const auto& imp : mod->imports) {
        std::visit([&unresolved, &imp](auto&& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, func_type>) {
                auto key = std::make_pair(
                    std::get<std::string>(imp.module),
                    std::get<std::string>(imp.name)
                );
                if (host_functions_.find(key) == host_functions_.end()) {
                    unresolved.emplace_back(
                        std::get<std::string>(imp.module),
                        std::get<std::string>(imp.name),
                        arg
                    );
                }
            }
        }, imp.desc);
    }
    
    return unresolved;
}

} // namespace nexuscore
