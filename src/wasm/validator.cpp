/**
 * @file validator.cpp
 * @brief WebAssembly module validator
 */

#include "nexuscore/wasm/binary_parser.hpp"
#include "nexuscore/utils/logger.hpp"

namespace nexuscore::wasm {

validator::validator() {}

bool validator::validate(const module& mod) {
    module_ = &mod;
    error_message_.clear();
    error_offset_ = 0;
    
    // Validate in order
    if (!validate_types()) return false;
    if (!validate_imports()) return false;
    if (!validate_functions()) return false;
    if (!validate_tables()) return false;
    if (!validate_memories()) return false;
    if (!validate_globals()) return false;
    if (!validate_exports()) return false;
    if (!validate_elements()) return false;
    if (!validate_code()) return false;
    if (!validate_data()) return false;
    
    return true;
}

bool validator::validate_types() {
    for (const auto& ft : module_->types) {
        if (!validate_func_type(ft)) {
            return false;
        }
    }
    return true;
}

bool validator::validate_func_type(const func_type& ft) {
    // Function types must have valid value types
    for (auto vt : ft.params) {
        if (vt != val_type::i32 && vt != val_type::i64 && 
            vt != val_type::f32 && vt != val_type::f64 &&
            vt != val_type::v128) {
            set_error("Invalid parameter type in function type");
            return false;
        }
    }
    for (auto vt : ft.results) {
        if (vt != val_type::i32 && vt != val_type::i64 && 
            vt != val_type::f32 && vt != val_type::f64 &&
            vt != val_type::v128) {
            set_error("Invalid result type in function type");
            return false;
        }
    }
    return true;
}

bool validator::validate_imports() {
    for (const auto& imp : module_->imports) {
        if (!std::holds_alternative<std::string>(imp.module) ||
            !std::holds_alternative<std::string>(imp.name)) {
            set_error("Invalid import format");
            return false;
        }
        
        std::visit([this](auto&& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, func_type>) {
                validate_func_type(arg);
            } else if constexpr (std::is_same_v<T, table_type_ext>) {
                validate_limits(arg.limits_);
                if (arg.elem_type != val_type::funcref && 
                    arg.elem_type != val_type::anyref) {
                    set_error("Invalid table element type");
                }
            } else if constexpr (std::is_same_v<T, memory_type_ext>) {
                validate_limits(arg.limits_);
            } else if constexpr (std::is_same_v<T, global_type_ext>) {
                if (arg.content_type != val_type::i32 && 
                    arg.content_type != val_type::i64 &&
                    arg.content_type != val_type::f32 &&
                    arg.content_type != val_type::f64 &&
                    arg.content_type != val_type::funcref &&
                    arg.content_type != val_type::externref) {
                    set_error("Invalid global type");
                }
            }
        }, imp.desc);
    }
    return true;
}

bool validator::validate_functions() {
    for (size_t i = 0; i < module_->funcs.size(); ++i) {
        if (module_->funcs[i].params.size() > 255 || 
            module_->funcs[i].results.size() > 1) {
            set_error("Function type limit exceeded at index " + std::to_string(i));
            return false;
        }
    }
    return true;
}

bool validator::validate_tables() {
    for (const auto& tt : module_->tables) {
        if (!validate_limits(tt.limits_)) {
            return false;
        }
        if (tt.elem_type != val_type::funcref && 
            tt.elem_type != val_type::anyref) {
            set_error("Invalid table element type");
            return false;
        }
    }
    return true;
}

bool validator::validate_memories() {
    for (const auto& mt : module_->memories) {
        if (!validate_limits(mt.limits_)) {
            return false;
        }
        // Memory size limit (1GB for MVP)
        if (mt.limits_.min > 16384) {
            set_error("Initial memory size exceeds limit");
            return false;
        }
    }
    return true;
}

bool validator::validate_globals() {
    for (const auto& gt : module_->globals) {
        if (gt.content_type != val_type::i32 && 
            gt.content_type != val_type::i64 &&
            gt.content_type != val_type::f32 &&
            gt.content_type != val_type::f64 &&
            gt.content_type != val_type::funcref &&
            gt.content_type != val_type::externref) {
            set_error("Invalid global content type");
            return false;
        }
    }
    return true;
}

bool validator::validate_exports() {
    for (const auto& exp : module_->exports) {
        std::visit([this, &exp](auto&& idx) {
            using T = std::decay_t<decltype(idx)>;
            uint32_t index = static_cast<uint32_t>(idx);
            
            if constexpr (std::is_same_v<T, uint32_t>) {
                // Check export kind
                // This would need to match against the actual index space
            }
        }, exp.desc);
    }
    return true;
}

bool validator::validate_elements() {
    for (const auto& elem : module_->elems) {
        if (elem.table_index >= module_->tables.size()) {
            set_error("Element table index out of bounds");
            return false;
        }
        
        if (elem.elem_kind != val_type::funcref && 
            elem.elem_kind != val_type::anyref) {
            set_error("Invalid element kind");
            return false;
        }
        
        for (auto func_idx : elem.func_indices) {
            if (func_idx >= module_->funcs.size()) {
                set_error("Element function index out of bounds");
                return false;
            }
        }
    }
    return true;
}

bool validator::validate_code() {
    if (module_->function_bodies.size() != module_->num_defined_functions()) {
        set_error("Function body count mismatch");
        return false;
    }
    
    for (size_t i = 0; i < module_->function_bodies.size(); ++i) {
        const auto& body = module_->function_bodies[i];
        const auto& func_type = module_->funcs[module_->num_func_imports + i];
        
        // Validate locals
        size_t total_locals = 0;
        for (auto vt : body.local_types) {
            total_locals++;
            if (vt != val_type::i32 && vt != val_type::i64 &&
                vt != val_type::f32 && vt != val_type::f64) {
                set_error("Invalid local type");
                return false;
            }
        }
        
        if (total_locals > 50000) {
            set_error("Too many locals");
            return false;
        }
        
        // Validate expression
        std::vector<val_type> result_types;
        // Expression validation would go here
    }
    
    return true;
}

bool validator::validate_data() {
    for (const auto& data : module_->datas) {
        if (!data.passive && data.memory_index >= module_->memories.size()) {
            set_error("Data memory index out of bounds");
            return false;
        }
    }
    return true;
}

bool validator::validate_limits(const limits& lim) {
    if (lim.min > 16384) {
        set_error("Limit minimum exceeds maximum");
        return false;
    }
    if (lim.max && *lim.max < lim.min) {
        set_error("Limit maximum less than minimum");
        return false;
    }
    if (lim.max && *lim.max > 16384) {
        set_error("Limit maximum exceeds allowed");
        return false;
    }
    return true;
}

bool validator::check_type(val_type expected, val_type actual) {
    return expected == actual;
}

bool validator::check_types_match(const std::vector<val_type>& expected,
                                   const std::vector<val_type>& actual) {
    return expected == actual;
}

void validator::set_error(const std::string& msg, size_t offset) {
    error_message_ = msg;
    error_offset_ = offset;
}

} // namespace nexuscore::wasm
