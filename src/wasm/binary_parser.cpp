/**
 * @file binary_parser.cpp
 * @brief WebAssembly binary format parser
 */

#include "nexuscore/wasm/binary_parser.hpp"
#include "nexuscore/utils/logger.hpp"
#include <cstring>
#include <bit>

namespace nexuscore::wasm {

binary_parser::binary_parser() {
    reset();
}

void binary_parser::reset() {
    buffer_.clear();
    pos_ = 0;
    module_ = std::make_shared<module>();
    error_message_.clear();
}

result<module_ptr> binary_parser::parse(const std::vector<uint8_t>& wasm_binary) {
    reset();
    buffer_ = wasm_binary;
    
    // Parse magic number and version
    if (!parse_magic_version()) {
        return std::unexpected(error_message_);
    }
    
    // Parse sections
    while (pos_ < buffer_.size()) {
        uint8_t section_id = read_u8();
        
        // 0 is custom section
        if (section_id == 0) {
            if (!parse_custom_section()) {
                return std::unexpected(error_message_);
            }
            continue;
        }
        
        // Check for known sections
        switch (static_cast<section_id>(section_id)) {
            case section_id::type:
                if (!parse_type_section()) return std::unexpected(error_message_);
                break;
            case section_id::import:
                if (!parse_import_section()) return std::unexpected(error_message_);
                break;
            case section_id::function:
                if (!parse_function_section()) return std::unexpected(error_message_);
                break;
            case section_id::table:
                if (!parse_table_section()) return std::unexpected(error_message_);
                break;
            case section_id::memory:
                if (!parse_memory_section()) return std::unexpected(error_message_);
                break;
            case section_id::global:
                if (!parse_global_section()) return std::unexpected(error_message_);
                break;
            case section_id::export_:
                if (!parse_export_section()) return std::unexpected(error_message_);
                break;
            case section_id::start:
                if (!parse_start_section()) return std::unexpected(error_message_);
                break;
            case section_id::elem:
                if (!parse_elem_section()) return std::unexpected(error_message_);
                break;
            case section_id::code:
                if (!parse_code_section()) return std::unexpected(error_message_);
                break;
            case section_id::data:
                if (!parse_data_section()) return std::unexpected(error_message_);
                break;
            case section_id::data_count:
                if (!parse_data_count_section()) return std::unexpected(error_message_);
                break;
            default:
                // Unknown section, skip it
                LOG_WARN("Unknown section ID: " + std::to_string(section_id));
                skip_section();
                break;
        }
    }
    
    // Update import counts
    update_import_counts();
    
    return module_;
}

bool binary_parser::parse_magic_version() {
    if (remaining() < 8) {
        error_message_ = "File too short for magic and version";
        return false;
    }
    
    uint32_t magic = read_u32();
    if (magic != module::MAGIC) {
        error_message_ = "Invalid magic number: 0x" + 
                        std::to_string(magic) + " (expected 0x6D736100)";
        return false;
    }
    
    uint32_t version = read_u32();
    if (version != module::CURRENT_VERSION) {
        LOG_WARN("WASM version mismatch: " + std::to_string(version) + 
                " (expected " + std::to_string(module::CURRENT_VERSION) + ")");
    }
    
    module_->version = version;
    return true;
}

bool binary_parser::parse_custom_section() {
    size_t section_start = pos_;
    uint32_t section_size = read_u32();
    size_t section_end = pos_ + section_size;
    
    // Read section name
    uint32_t name_len = read_u32();
    std::string name = read_bytes(name_len);
    
    // Check for name section
    if (name == "name") {
        parse_name_section(section_end);
    } else {
        // Store as generic custom data
        module_->name = name;
    }
    
    pos_ = section_end;
    return true;
}

bool binary_parser::parse_type_section() {
    uint32_t count = read_u32();
    module_->types.reserve(count);
    
    for (uint32_t i = 0; i < count; ++i) {
        func_type ft;
        
        uint8_t form = read_u8();
        if (form != 0x60) { // func type
            error_message_ = "Invalid type form: " + std::to_string(form);
            return false;
        }
        
        // Read params
        uint32_t param_count = read_u32();
        ft.params.reserve(param_count);
        for (uint32_t j = 0; j < param_count; ++j) {
            ft.params.push_back(read_val_type());
        }
        
        // Read results
        uint32_t result_count = read_u32();
        ft.results.reserve(result_count);
        for (uint32_t j = 0; j < result_count; ++j) {
            ft.results.push_back(read_val_type());
        }
        
        module_->types.push_back(ft);
    }
    
    return true;
}

bool binary_parser::parse_import_section() {
    uint32_t count = read_u32();
    module_->imports.reserve(count);
    
    for (uint32_t i = 0; i < count; ++i) {
        import_desc imp;
        
        uint32_t module_len = read_u32();
        imp.module = read_bytes(module_len);
        
        uint32_t name_len = read_u32();
        imp.name = read_bytes(name_len);
        
        uint8_t desc_type = read_u8();
        
        switch (desc_type) {
            case 0: { // function
                uint32_t type_idx = read_u32();
                imp.desc = module_->types[type_idx];
                break;
            }
            case 1: { // table
                table_type_ext tt;
                tt.elem_type = read_val_type();
                tt.limits_ = read_limits();
                imp.desc = tt;
                break;
            }
            case 2: { // memory
                memory_type_ext mt;
                mt.limits_ = read_limits();
                imp.desc = mt;
                break;
            }
            case 3: { // global
                global_type_ext gt;
                gt.content_type = read_val_type();
                gt.mutability = read_u8() != 0;
                imp.desc = gt;
                break;
            }
            default:
                error_message_ = "Invalid import descriptor type: " + 
                                std::to_string(desc_type);
                return false;
        }
        
        module_->imports.push_back(imp);
    }
    
    return true;
}

bool binary_parser::parse_function_section() {
    uint32_t count = read_u32();
    module_->funcs.reserve(count);
    
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t type_idx = read_u32();
        if (type_idx >= module_->types.size()) {
            error_message_ = "Function type index out of bounds: " + 
                            std::to_string(type_idx);
            return false;
        }
        module_->funcs.push_back(module_->types[type_idx]);
    }
    
    return true;
}

bool binary_parser::parse_table_section() {
    uint32_t count = read_u32();
    module_->tables.reserve(count);
    
    for (uint32_t i = 0; i < count; ++i) {
        table_type_ext tt;
        tt.elem_type = read_val_type();
        tt.limits_ = read_limits();
        module_->tables.push_back(tt);
    }
    
    return true;
}

bool binary_parser::parse_memory_section() {
    uint32_t count = read_u32();
    module_->memories.reserve(count);
    
    for (uint32_t i = 0; i < count; ++i) {
        memory_type_ext mt;
        mt.limits_ = read_limits();
        module_->memories.push_back(mt);
    }
    
    return true;
}

bool binary_parser::parse_global_section() {
    uint32_t count = read_u32();
    module_->globals.reserve(count);
    
    for (uint32_t i = 0; i < count; ++i) {
        global_type_ext gt;
        gt.content_type = read_val_type();
        gt.mutability = read_u8() != 0;
        
        // Read init expression
        expression init_expr = parse_expression();
        
        global_type_ext_with_init gti;
        gti.type = gt;
        gti.init = init_expr;
        
        module_->globals.push_back(gt);
    }
    
    return true;
}

bool binary_parser::parse_export_section() {
    uint32_t count = read_u32();
    module_->exports.reserve(count);
    
    for (uint32_t i = 0; i < count; ++i) {
        export_desc exp;
        
        uint32_t name_len = read_u32();
        exp.name = read_bytes(name_len);
        
        uint8_t kind = read_u8();
        
        switch (kind) {
            case 0: // function
            case 1: // table
            case 2: // memory
            case 3: // global
                exp.desc = read_u32();
                break;
            default:
                error_message_ = "Invalid export kind: " + std::to_string(kind);
                return false;
        }
        
        module_->exports.push_back(exp);
    }
    
    return true;
}

bool binary_parser::parse_start_section() {
    uint32_t func_idx = read_u32();
    module_->start_function.push_back(block_type{});
    return true;
}

bool binary_parser::parse_elem_section() {
    uint32_t count = read_u32();
    module_->elems.reserve(count);
    
    for (uint32_t i = 0; i < count; ++i) {
        elem_segment elem;
        
        uint8_t flags = read_u8();
        
        if ((flags & 0x01) == 0) {
            // Passive or active with table 0 and passive elem kind
            uint32_t table_idx = (flags & 0x02) ? read_u32() : 0;
            expression offset = parse_expression();
            
            elem.table_index = table_idx;
            elem.offset = offset;
            elem.passive = false;
        } else if ((flags & 0x01) == 1) {
            // Passive
            elem.passive = true;
        } else if ((flags & 0x04) == 0) {
            // Active with explicit table and elem kind
            uint32_t table_idx = read_u32();
            expression offset = parse_expression();
            
            elem.table_index = table_idx;
            elem.offset = offset;
            elem.passive = false;
        } else {
            // Declarative
            elem.passive = true;
        }
        
        if ((flags & 0x03) == 0x02 || (flags & 0x03) == 0x03) {
            // Has elem kind
            elem.elem_kind = val_type::funcref;
        } else if ((flags & 0x03) == 0x00 || (flags & 0x03) == 0x01) {
            // Has explicit type
            if ((flags & 0x04) == 0) {
                elem.elem_kind = read_val_type();
            }
        }
        
        // Read element items
        if (elem.passive) {
            if ((flags & 0x03) == 0x01 || (flags & 0x03) == 0x03) {
                uint32_t elem_count = read_u32();
                elem.func_indices.reserve(elem_count);
                for (uint32_t j = 0; j < elem_count; ++j) {
                    elem.func_indices.push_back(read_u32());
                }
            }
        } else {
            if ((flags & 0x03) == 0x00) {
                uint32_t elem_count = read_u32();
                elem.func_indices.reserve(elem_count);
                for (uint32_t j = 0; j < elem_count; ++j) {
                    elem.func_indices.push_back(read_u32());
                }
            }
        }
        
        module_->elems.push_back(elem);
    }
    
    return true;
}

bool binary_parser::parse_code_section() {
    uint32_t count = read_u32();
    module_->function_bodies.reserve(count);
    
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t body_size = read_u32();
        size_t body_end = pos_ + body_size;
        
        func_body body;
        
        // Read locals
        uint32_t local_count = read_u32();
        body.local_types.reserve(local_count);
        for (uint32_t j = 0; j < local_count; ++j) {
            uint32_t n = read_u32();
            val_type type = read_val_type();
            for (uint32_t k = 0; k < n; ++k) {
                body.local_types.push_back(type);
            }
        }
        
        // Read expression
        body.body = parse_expression();
        
        // Ensure body ends with 0x0B (end)
        if (body.body.instructions.empty() || 
            body.body.instructions.back().op != opcode::end) {
            error_message_ = "Function body must end with 'end'";
            return false;
        }
        
        module_->function_bodies.push_back(body);
        pos_ = body_end;
    }
    
    return true;
}

bool binary_parser::parse_data_section() {
    uint32_t count = read_u32();
    module_->datas.reserve(count);
    
    for (uint32_t i = 0; i < count; ++i) {
        data_segment data;
        
        uint8_t flags = read_u8();
        
        if ((flags & 0x01) == 0) {
            // Active memory
            uint32_t mem_idx = (flags & 0x02) ? read_u32() : 0;
            expression offset = parse_expression();
            
            data.memory_index = mem_idx;
            data.offset = offset;
            data.passive = false;
        } else {
            // Passive
            data.passive = true;
        }
        
        // Read data
        if (!data.passive) {
            uint32_t data_size = read_u32();
            data.init_data = read_bytes(data_size);
        } else {
            uint32_t data_size = read_u32();
            data.init_data = read_bytes(data_size);
        }
        
        module_->datas.push_back(data);
    }
    
    return true;
}

bool binary_parser::parse_data_count_section() {
    uint32_t count = read_u32();
    // Data count section is informational
    return true;
}

void binary_parser::parse_name_section(size_t end) {
    while (pos_ < end) {
        uint8_t name_type = read_u8();
        uint32_t name_size = read_u32();
        size_t subsection_end = pos_ + name_size;
        
        switch (name_type) {
            case 0: // Module name
                module_->name = read_bytes(name_size);
                break;
            case 1: // Function names
                parse_name_map(module_->func_names);
                break;
            case 2: // Local names
                // Map of function index -> map of local index -> name
                while (pos_ < subsection_end) {
                    uint32_t func_idx = read_u32();
                    parse_name_map(module_->local_names);
                }
                break;
            default:
                pos_ = subsection_end;
                break;
        }
        
        pos_ = subsection_end;
    }
}

void binary_parser::parse_name_map(std::unordered_map<uint32_t, std::string>& map) {
    uint32_t count = read_u32();
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t idx = read_u32();
        uint32_t name_len = read_u32();
        map[idx] = read_bytes(name_len);
    }
}

expression binary_parser::parse_expression() {
    expression expr;
    
    while (pos_ < buffer_.size()) {
        uint8_t byte = read_u8();
        
        // Check for end
        if (byte == 0x0B) {
            expr.instructions.push_back(instruction{opcode::end, {}});
            break;
        }
        
        // Parse instruction
        instruction inst = parse_instruction(byte);
        expr.instructions.push_back(inst);
    }
    
    return expr;
}

instruction binary_parser::parse_instruction(uint8_t first_byte) {
    instruction inst;
    
    // Handle two-byte opcodes (0xFC, 0xFD, 0xFE)
    if (first_byte == 0xFC) {
        uint8_t second = read_u8();
        inst.op = static_cast<opcode>(0xFC00 | second);
        
        // Parse immediate for memory instructions
        switch (second) {
            case 0x00: case 0x01: // memory.init, data.drop
                inst.immediate.push_back(read_u32());
                break;
            case 0x02: // memory.copy
                // No immediate
                break;
            case 0x08: case 0x09: // table.init, elem.drop
                inst.immediate.push_back(read_u32());
                break;
            case 0x0A: // table.copy
                // No immediate
                break;
            case 0x0B: // table.grow
            case 0x0C: // table.size
            case 0x0D: // table.fill
                // No immediate
                break;
            default:
                // Parse any additional immediates
                break;
        }
    } else if (first_byte == 0xFD) {
        uint32_t second = read_u32();
        inst.op = static_cast<opcode>(0xFD0000 | second);
        // Parse SIMD immediate (align, offset)
        // This is simplified
    } else if (first_byte == 0xFE) {
        uint8_t second = read_u8();
        inst.op = static_cast<opcode>(0xFE00 | second);
    } else {
        inst.op = static_cast<opcode>(first_byte);
        
        // Parse immediates based on opcode
        switch (static_cast<opcode>(first_byte)) {
            case opcode::block:
            case opcode::loop:
            case opcode::if_: {
                int8_t bt = read_s8();
                inst.immediate.push_back(static_cast<uint8_t>(bt));
                break;
            }
            case opcode::br:
            case opcode::br_if: {
                uint32_t label = read_u32();
                // Store label in immediate
                inst.immediate.resize(4);
                std::memcpy(inst.immediate.data(), &label, 4);
                break;
            }
            case opcode::br_table: {
                uint32_t table_len = read_u32();
                inst.immediate.resize((table_len + 2) * 4);
                uint8_t* ptr = inst.immediate.data();
                std::memcpy(ptr, &table_len, 4);
                ptr += 4;
                for (uint32_t i = 0; i < table_len; ++i) {
                    uint32_t label = read_u32();
                    std::memcpy(ptr, &label, 4);
                    ptr += 4;
                }
                uint32_t default_label = read_u32();
                std::memcpy(ptr, &default_label, 4);
                break;
            }
            case opcode::call: {
                uint32_t func_idx = read_u32();
                inst.immediate.resize(4);
                std::memcpy(inst.immediate.data(), &func_idx, 4);
                break;
            }
            case opcode::call_indirect: {
                uint32_t type_idx = read_u32();
                uint32_t table_idx = read_u32();
                inst.immediate.resize(8);
                std::memcpy(inst.immediate.data(), &type_idx, 4);
                std::memcpy(inst.immediate.data() + 4, &table_idx, 4);
                break;
            }
            case opcode::local_get:
            case opcode::local_set:
            case opcode::local_tee:
            case opcode::global_get:
            case opcode::global_set: {
                uint32_t idx = read_u32();
                inst.immediate.resize(4);
                std::memcpy(inst.immediate.data(), &idx, 4);
                break;
            }
            case opcode::table_get:
            case opcode::table_set: {
                uint32_t table_idx = read_u32();
                inst.immediate.push_back(table_idx);
                break;
            }
            case opcode::i32_load:
            case opcode::i64_load:
            case opcode::f32_load:
            case opcode::f64_load:
            case opcode::i32_load8_s:
            case opcode::i32_load8_u:
            case opcode::i32_load16_s:
            case opcode::i32_load16_u:
            case opcode::i64_load8_s:
            case opcode::i64_load8_u:
            case opcode::i64_load16_s:
            case opcode::i64_load16_u:
            case opcode::i64_load32_s:
            case opcode::i64_load32_u:
            case opcode::i32_store:
            case opcode::i64_store:
            case opcode::f32_store:
            case opcode::f64_store:
            case opcode::i32_store8:
            case opcode::i32_store16:
            case opcode::i64_store8:
            case opcode::i64_store16:
            case opcode::i64_store32: {
                uint32_t align = read_u32();
                uint32_t offset = read_u32();
                inst.immediate.resize(8);
                std::memcpy(inst.immediate.data(), &align, 4);
                std::memcpy(inst.immediate.data() + 4, &offset, 4);
                break;
            }
            case opcode::memory_size:
            case opcode::memory_grow:
                // No immediate in MVP
                break;
            case opcode::i32_const: {
                int32_t val = read_i32();
                inst.immediate.resize(4);
                std::memcpy(inst.immediate.data(), &val, 4);
                break;
            }
            case opcode::i64_const: {
                int64_t val = read_i64();
                inst.immediate.resize(8);
                std::memcpy(inst.immediate.data(), &val, 8);
                break;
            }
            case opcode::f32_const: {
                uint32_t val = read_u32();
                inst.immediate.resize(4);
                std::memcpy(inst.immediate.data(), &val, 4);
                break;
            }
            case opcode::f64_const: {
                uint64_t val = read_u64();
                inst.immediate.resize(8);
                std::memcpy(inst.immediate.data(), &val, 8);
                break;
            }
            case opcode::ref_func: {
                uint32_t func_idx = read_u32();
                inst.immediate.resize(4);
                std::memcpy(inst.immediate.data(), &func_idx, 4);
                break;
            }
            case opcode::ref_null: {
                val_type vt = read_val_type();
                inst.immediate.push_back(static_cast<uint8_t>(vt));
                break;
            }
            default:
                break;
        }
    }
    
    return inst;
}

val_type binary_parser::read_val_type() {
    int8_t type = read_s8();
    return static_cast<val_type>(type);
}

limits binary_parser::read_limits() {
    limits lim;
    uint8_t flag = read_u8();
    
    lim.min = read_u32();
    
    if (flag == 0x00) {
        // No max
    } else if (flag == 0x01) {
        lim.max = read_u32();
    }
    
    return lim;
}

void binary_parser::skip_section() {
    if (remaining() < 4) return;
    uint32_t section_size = read_u32();
    pos_ += section_size;
}

void binary_parser::update_import_counts() {
    module_->num_func_imports = 0;
    module_->num_table_imports = 0;
    module_->num_mem_imports = 0;
    module_->num_global_imports = 0;
    
    for (const auto& imp : module_->imports) {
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
        }, imp.desc);
    }
}

} // namespace nexuscore::wasm
