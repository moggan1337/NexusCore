#pragma once

/**
 * @file types.hpp
 * @brief Core type definitions for WebAssembly runtime
 */

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <array>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <optional>
#include <memory>
#include <functional>
#include <span>
#include <expected>
#include "nexuscore_config.h"

namespace nexuscore {

// ============================================================================
// WebAssembly Value Types
// ============================================================================

enum class val_type : uint8_t {
    i32 = 0x7F,
    i64 = 0x7E,
    f32 = 0x7D,
    f64 = 0x7C,
    v128 = 0x7B,
    funcref = 0x70,
    externref = 0x6F,
    anyref = 0x6E,
    nullref = 0x71,
    exnref = 0x68,
    i8 = 0x7A,
    i16 = 0x79,
};

constexpr size_t val_type_size(val_type type) {
    switch (type) {
        case val_type::i32:
        case val_type::f32:
        case val_type::funcref:
        case val_type::externref:
        case val_type::anyref:
        case val_type::nullref:
        case val_type::exnref:
            return 4;
        case val_type::i64:
        case val_type::f64:
            return 8;
        case val_type::v128:
            return 16;
        case val_type::i8:
            return 1;
        case val_type::i16:
            return 2;
        default:
            return 0;
    }
}

constexpr const char* val_type_name(val_type type) {
    switch (type) {
        case val_type::i32: return "i32";
        case val_type::i64: return "i64";
        case val_type::f32: return "f32";
        case val_type::f64: return "f64";
        case val_type::v128: return "v128";
        case val_type::funcref: return "funcref";
        case val_type::externref: return "externref";
        case val_type::anyref: return "anyref";
        case val_type::nullref: return "nullref";
        case val_type::exnref: return "exnref";
        case val_type::i8: return "i8";
        case val_type::i16: return "i16";
        default: return "unknown";
    }
}

// Result type for operations that can fail
template<typename T>
using result = std::expected<T, std::string>;

// Span types for zero-copy memory access
template<typename T>
using span = std::span<T>;

template<typename T>
using owned_span = std::vector<T>;

// ============================================================================
// WebAssembly Structure Types
// ============================================================================

struct func_type {
    std::vector<val_type> params;
    std::vector<val_type> results;
    
    bool operator==(const func_type& other) const {
        return params == other.params && results == other.results;
    }
};

struct struct_type {
    std::vector<field_type> fields;
    bool mutability = false;
};

struct field_type {
    val_type type;
    bool mutable_ = false;
};

struct array_type {
    val_type element_type;
    bool mutable_ = false;
};

using global_type = val_type;
using table_type = val_type;
using memory_type = uint32_t; // Initial and maximum page count

struct limits {
    uint32_t min = 0;
    std::optional<uint32_t> max;
    
    bool is_unbounded() const { return !max.has_value(); }
};

struct table_type_ext {
    limits limits_;
    val_type elem_type;
};

struct memory_type_ext {
    limits limits_;
};

struct global_type_ext {
    val_type content_type;
    bool mutability;
};

// Import/Export types
struct import_desc {
    std::string module;
    std::string name;
    std::variant<func_type, table_type_ext, memory_type_ext, global_type_ext> desc;
};

struct export_desc {
    std::string name;
    std::variant<uint32_t, uint32_t, uint32_t, uint32_t> desc; // func, table, mem, global
};

// ============================================================================
// Instruction Opcodes
// ============================================================================

enum class opcode : uint8_t {
    // Control flow
    unreachable = 0x00,
    nop = 0x01,
    block = 0x02,
    loop = 0x03,
    if_ = 0x04,
    else_ = 0x05,
    end = 0x0B,
    br = 0x0C,
    br_if = 0x0D,
    br_table = 0x0E,
    return_ = 0x0F,
    call = 0x10,
    call_indirect = 0x11,
    
    // Parametric instructions
    drop = 0x1A,
    select = 0x1B,
    select_t = 0x1C,
    
    // Local variable instructions
    local_get = 0x20,
    local_set = 0x21,
    local_tee = 0x22,
    global_get = 0x23,
    global_set = 0x24,
    
    // Table instructions
    table_get = 0x25,
    table_set = 0x26,
    table_init = 0xFC17,
    elem_drop = 0xFC18,
    table_copy = 0xFC19,
    table_grow = 0xFC1F,
    table_size = 0xFC20,
    table_fill = 0xFC21,
    
    // Memory instructions
    memory_size = 0x3F,
    memory_grow = 0x40,
    
    // I32 instructions
    i32_load = 0x28,
    i64_load = 0x29,
    f32_load = 0x2A,
    f64_load = 0x2B,
    i32_load8_s = 0x2C,
    i32_load8_u = 0x2D,
    i32_load16_s = 0x2E,
    i32_load16_u = 0x2F,
    i64_load8_s = 0x30,
    i64_load8_u = 0x31,
    i64_load16_s = 0x32,
    i64_load16_u = 0x33,
    i64_load32_s = 0x34,
    i64_load32_u = 0x35,
    
    i32_store = 0x36,
    i64_store = 0x37,
    f32_store = 0x38,
    f64_store = 0x39,
    i32_store8 = 0x3A,
    i32_store16 = 0x3B,
    i64_store8 = 0x3C,
    i64_store16 = 0x3D,
    i64_store32 = 0x3E,
    
    // I32 constant
    i32_const = 0x41,
    i64_const = 0x42,
    f32_const = 0x43,
    f64_const = 0x44,
    
    // Numeric instructions
    i32_eqz = 0x45,
    i32_eq = 0x46,
    i32_ne = 0x47,
    i32_lt_s = 0x48,
    i32_lt_u = 0x49,
    i32_gt_s = 0x4A,
    i32_gt_u = 0x4B,
    i32_le_s = 0x4C,
    i32_le_u = 0x4D,
    i32_ge_s = 0x4E,
    i32_ge_u = 0x4F,
    
    i64_eqz = 0x50,
    i64_eq = 0x51,
    i64_ne = 0x52,
    i64_lt_s = 0x53,
    i64_lt_u = 0x54,
    i64_gt_s = 0x55,
    i64_gt_u = 0x56,
    i64_le_s = 0x57,
    i64_le_u = 0x58,
    i64_ge_s = 0x59,
    i64_ge_u = 0x5A,
    
    f32_eq = 0x5B,
    f32_ne = 0x5C,
    f32_lt = 0x5D,
    f32_gt = 0x5E,
    f32_le = 0x5F,
    f32_ge = 0x60,
    
    f64_eq = 0x61,
    f64_ne = 0x62,
    f64_lt = 0x63,
    f64_gt = 0x64,
    f64_le = 0x65,
    f64_ge = 0x66,
    
    i32_clz = 0x67,
    i32_ctz = 0x68,
    i32_popcnt = 0x69,
    i32_add = 0x6A,
    i32_sub = 0x6B,
    i32_mul = 0x6C,
    i32_div_s = 0x6D,
    i32_div_u = 0x6E,
    i32_rem_s = 0x6F,
    i32_rem_u = 0x70,
    i32_and = 0x71,
    i32_or = 0x72,
    i32_xor = 0x73,
    i32_shl = 0x74,
    i32_shr_s = 0x75,
    i32_shr_u = 0x76,
    i32_rotl = 0x77,
    i32_rotr = 0x78,
    
    i64_clz = 0x79,
    i64_ctz = 0x7A,
    i64_popcnt = 0x7B,
    i64_add = 0x7C,
    i64_sub = 0x7D,
    i64_mul = 0x7E,
    i64_div_s = 0x7F,
    i64_div_u = 0x80,
    i64_rem_s = 0x81,
    i64_rem_u = 0x82,
    i64_and = 0x83,
    i64_or = 0x84,
    i64_xor = 0x85,
    i64_shl = 0x86,
    i64_shr_s = 0x87,
    i64_shr_u = 0x88,
    i64_rotl = 0x89,
    i64_rotr = 0x8A,
    
    f32_abs = 0x8B,
    f32_neg = 0x8C,
    f32_ceil = 0x8D,
    f32_floor = 0x8E,
    f32_trunc = 0x8F,
    f32_nearest = 0x90,
    f32_sqrt = 0x91,
    f32_add = 0x92,
    f32_sub = 0x93,
    f32_mul = 0x94,
    f32_div = 0x95,
    f32_min = 0x96,
    f32_max = 0x97,
    f32_copysign = 0x98,
    
    f64_abs = 0x99,
    f64_neg = 0x9A,
    f64_ceil = 0x9B,
    f64_floor = 0x9C,
    f64_trunc = 0x9D,
    f64_nearest = 0x9E,
    f64_sqrt = 0x9F,
    f64_add = 0xA0,
    f64_sub = 0xA1,
    f64_mul = 0xA2,
    f64_div = 0xA3,
    f64_min = 0xA4,
    f64_max = 0xA5,
    f64_copysign = 0xA6,
    
    // Conversion instructions
    i32_wrap_i64 = 0xA7,
    i32_trunc_f32_s = 0xA8,
    i32_trunc_f32_u = 0xA9,
    i32_trunc_f64_s = 0xAA,
    i32_trunc_f64_u = 0xAB,
    i64_extend_i32_s = 0xAC,
    i64_extend_i32_u = 0xAD,
    i64_trunc_f32_s = 0xAE,
    i64_trunc_f32_u = 0xAF,
    i64_trunc_f64_s = 0xB0,
    i64_trunc_f64_u = 0xB1,
    f32_demote_f64 = 0xB6,
    f32_convert_i32_s = 0xB2,
    f32_convert_i32_u = 0xB3,
    f32_convert_i64_s = 0xB4,
    f32_convert_i64_u = 0xB5,
    f64_promote_f32 = 0xBB,
    f64_convert_i32_s = 0xB7,
    f64_convert_i32_u = 0xB8,
    f64_convert_i64_s = 0xB9,
    f64_convert_i64_u = 0xBA,
    
    // Reference instructions
    ref_null = 0xD0,
    ref_is_null = 0xD1,
    ref_func = 0xD2,
    
    // Exception handling
    try_table = 0x17,
    throw = 0x06,
    rethrow = 0x09,
    throw_ref = 0x0A,
    
    // GC instructions
    struct_new = 0x52,
    struct_new_default = 0x53,
    struct_get = 0x54,
    struct_get_s = 0x55,
    struct_get_u = 0x56,
    struct_set = 0x57,
    array_new = 0x58,
    array_new_default = 0x59,
    array_new_fixed = 0x5A,
    array_get = 0x5B,
    array_get_s = 0x5C,
    array_get_u = 0x5D,
    array_set = 0x5E,
    array_len = 0x5F,
    array_copy = 0x60,
    array_fill = 0x61,
    array_init_data = 0x52,
    array_init_elem = 0x53,
    ref_as_non_null = 0xD3,
    br_on_null = 0xD4,
    ref_eq = 0xD5,
    ref_is_null_checked = 0xD6,
    i31_new = 0x80,
    i31_get_s = 0x81,
    i31_get_u = 0x82,
    
    // SIMD instructions (0xFD prefix)
    v128_load = 0xFD00,
    v128_store = 0xFD01,
    v128_const = 0xFD02,
    i8x16_splat = 0xFD03,
    i8x16_extract_lane_s = 0xFD04,
    i8x16_extract_lane_u = 0xFD05,
    i8x16_replace_lane = 0xFD06,
    i16x8_splat = 0xFD07,
    i16x8_extract_lane_s = 0xFD08,
    i16x8_extract_lane_u = 0xFD09,
    i16x8_replace_lane = 0xFD0A,
    i32x4_splat = 0xFD0B,
    i32x4_extract_lane = 0xFD0C,
    i32x4_replace_lane = 0xFD0D,
    i64x2_splat = 0xFD0E,
    i64x2_extract_lane = 0xFD0F,
    i64x2_replace_lane = 0xFD10,
    f32x4_splat = 0xFD11,
    f32x4_extract_lane = 0xFD12,
    f32x4_replace_lane = 0xFD13,
    f64x2_splat = 0xFD14,
    f64x2_extract_lane = 0xFD15,
    f64x2_replace_lane = 0xFD16,
    
    // Memory atomic instructions (0xFE prefix)
    memory_atomic_notify = 0xFE00,
    memory_atomic_wait32 = 0xFE01,
    memory_atomic_wait64 = 0xFE02,
    memory_atomic_fence = 0xFE03,
    
    // SIMD memory (0xFD prefix with memory.align)
    v128_load8_splat = 0xFD20,
    v128_load16_splat = 0xFD21,
    v128_load32_splat = 0xFD22,
    v128_load64_splat = 0xFD23,
    v128_load8x8_s = 0xFD24,
    v128_load8x8_u = 0xFD25,
    v128_load16x4_s = 0xFD26,
    v128_load16x4_u = 0xFD27,
    v128_load32x2_s = 0xFD28,
    v128_load32x2_u = 0xFD29,
    v128_load32_zero = 0xFD2A,
    v128_load64_zero = 0xFD2B,
    
    // SIMD binary operations
    i8x16_add = 0xFD60,
    i8x16_add_saturate_s = 0xFD6C,
    i8x16_add_saturate_u = 0xFD6D,
    i8x16_sub = 0xFD61,
    i16x8_add = 0xFD6E,
    i16x8_sub = 0xFD6F,
    i32x4_add = 0xFD70,
    i32x4_sub = 0xFD71,
    i64x2_add = 0xFD7A,
    i64x2_sub = 0xFD7B,
    
    // More SIMD operations
    i8x16_shl = 0xFD7C,
    i16x8_shl = 0xFD7D,
    i32x4_shl = 0xFD7E,
    i64x2_shl = 0xFD7F,
    i8x16_shr_s = 0xFD80,
    i8x16_shr_u = 0xFD81,
    i16x8_shr_s = 0xFD82,
    i16x8_shr_u = 0xFD83,
    i32x4_shr_s = 0xFD84,
    i32x4_shr_u = 0xFD85,
    i64x2_shr_s = 0xFD86,
    i64x2_shr_u = 0xFD87,
    
    // Atomic rmw operations (0xFE prefix)
    i32_atomic_load = 0xFE10,
    i64_atomic_load = 0xFE11,
    i32_atomic_store = 0xFE12,
    i64_atomic_store = 0xFE13,
    i32_atomic_rmw_add = 0xFE14,
    i64_atomic_rmw_add = 0xFE15,
    i32_atomic_rmw_sub = 0xFE16,
    i32_atomic_rmw_and = 0xFE17,
    i64_atomic_rmw_and = 0xFE18,
    i32_atomic_rmw_or = 0xFE19,
    i64_atomic_rmw_or = 0xFE1A,
    i32_atomic_rmw_xor = 0xFE1B,
    i64_atomic_rmw_xor = 0xFE1C,
    i32_atomic_rmw_xchg = 0xFE1D,
    i64_atomic_rmw_xchg = 0xFE1E,
    i32_atomic_rmw_cmpxchg = 0xFE1F,
    i64_atomic_rmw_cmpxchg = 0xFE20,
};

// Extended opcode for two-byte opcodes
struct extended_opcode {
    uint8_t prefix;
    opcode op;
};

// ============================================================================
// Expression and Block Types
// ============================================================================

struct block_type {
    std::optional<val_type> result_type;
    
    static block_type from_val_type(std::optional<val_type> vt) {
        return block_type{vt};
    }
    
    static block_type empty() {
        return block_type{std::nullopt};
    }
};

enum class expr_type {
    plain,
    block,
    loop,
    if_,
};

struct instruction {
    opcode op;
    std::vector<uint8_t> immediate;
    
    template<typename T>
    T get_immediate() const {
        static_assert(std::is_trivially_copyable_v<T>);
        T result{};
        if (immediate.size() >= sizeof(T)) {
            std::memcpy(&result, immediate.data(), sizeof(T));
        }
        return result;
    }
};

struct expression {
    std::vector<instruction> instructions;
};

struct func_body {
    expression body;
    std::vector<val_type> local_types;
};

// ============================================================================
// Module Section Types
// ============================================================================

struct data_segment {
    uint32_t memory_index = 0;
    expression offset;
    std::vector<uint8_t> init_data;
    bool passive = false;
};

struct elem_segment {
    uint32_t table_index = 0;
    expression offset;
    std::vector<uint32_t> func_indices;
    bool passive = false;
    val_type elem_kind = val_type::funcref;
};

struct tag_type {
    uint8_t attribute = 0;
    func_type type;
};

struct exception_type {
    uint32_t tag_index = 0;
    std::vector<uint8_t> payload;
};

struct try_block {
    block_type type;
    expression body;
    std::vector<struct catch_clause> clauses;
};

struct catch_clause {
    uint32_t tag_index;
    expression body;
};

struct tag_instruction {
    uint32_t tag_index;
};

struct throw_instruction {
    uint32_t tag_index;
    std::vector<value> args;
};

// ============================================================================
// Reference Types
// ============================================================================

using func_idx = uint32_t;
using type_idx = uint32_t;
using table_idx = uint32_t;
using mem_idx = uint32_t;
using global_idx = uint32_t;
using elem_idx = uint32_t;
using data_idx = uint32_t;
using local_idx = uint32_t;
using label_idx = uint32_t;

struct table_inst {
    limits limits_;
    std::vector<std::variant<std::monostate, func_idx, externref>> entries;
};

struct memory_inst {
    limits limits_;
    std::vector<uint8_t> data;
};

struct global_inst {
    val_type type;
    value value_;
    bool mut;
};

struct elem_inst {
    val_type elem_type;
    std::vector<std::variant<std::monostate, func_idx, externref>> elem;
};

// ============================================================================
// Stack Frame Types
// ============================================================================

enum class frame_type {
    block,
    loop,
    if_,
    function,
};

struct activation_frame {
    uint32_t func_idx;
    uint32_t arity;
    size_t locals_offset;
    size_t inst_ptr;
    std::vector<label_idx> label_arity;
};

struct label {
    frame_type frame_type_;
    uint32_t arity;
    size_t continuation_pc;
    size_t target_pc;
};

struct stack_value {
    val_type type;
    union {
        int32_t i32;
        int64_t i64;
        float f32;
        double f64;
        uint8_t v128[16];
        void* ref;
    } data;
};

// ============================================================================
// Architecture Types
// ============================================================================

enum class architecture {
    x86_64,
    aarch64,
    unknown,
};

constexpr architecture get_host_architecture() {
#if defined(__x86_64__) || defined(_M_X64)
    return architecture::x86_64;
#elif defined(__aarch64__) || defined(_M_ARM64)
    return architecture::aarch64;
#else
    return architecture::unknown;
#endif
}

// ============================================================================
// Error Types
// ============================================================================

enum class error_code {
    success = 0,
    parse_error,
    validation_error,
    type_error,
    link_error,
    out_of_bounds,
    stack_overflow,
    stack_underflow,
    division_by_zero,
    integer_overflow,
    invalid_conversion,
    unreachable,
    indirect_call_type_mismatch,
    uninitialized_element,
    uninitialized_global,
    memory_out_of_bounds,
    table_out_of_bounds,
    out_of_memory,
    jit_compilation_error,
    wasm_trap,
    wasi_error,
    thread_error,
    gc_error,
    unknown,
};

struct error {
    error_code code;
    std::string message;
    
    operator bool() const { return code != error_code::success; }
};

// ============================================================================
// Configuration Types
// ============================================================================

struct runtime_config {
    bool enable_jit = true;
    bool enable_gc = true;
    bool enable_wasi = true;
    bool enable_threading = true;
    bool enable_exceptions = true;
    bool enable_simd = true;
    bool enable_bulk_memory = true;
    bool enable_reference_types = true;
    
    size_t initial_memory_pages = 256; // 16MB
    size_t max_memory_pages = 65536; // 4GB
    size_t initial_stack_size = 2 * 1024 * 1024;
    size_t max_stack_frames = 1024;
    size_t max_table_size = 1024 * 1024;
    size_t max_memory_size = 1024 * 1024 * 1024;
    
    int jit_optimization_level = 3;
    size_t jit_cache_size = 16 * 1024 * 1024;
    
    int gc_threshold_percent = 80;
    size_t gc_heap_size = 32 * 1024 * 1024;
    
    std::string wasi_preopened_dir;
    std::string wasi_working_dir;
};

} // namespace nexuscore
