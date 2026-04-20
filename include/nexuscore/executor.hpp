#pragma once

/**
 * @file executor.hpp
 * @brief WebAssembly instruction execution engine
 */

#include "instance.hpp"
#include "value.hpp"
#include "trap.hpp"
#include <vector>
#include <stack>
#include <span>
#include <optional>
#include <functional>

namespace nexuscore {

/**
 * @brief Execution frame for control flow
 */
struct frame {
    uint32_t func_idx;
    uint32_t arity;
    size_t locals_offset;
    size_t inst_ptr;
    std::vector<size_t> label_offsets;
    
    frame() = default;
    frame(uint32_t fi, uint32_t ar, size_t lo, size_t ip)
        : func_idx(fi), arity(ar), locals_offset(lo), inst_ptr(ip) {}
};

/**
 * @brief Control stack label
 */
struct label {
    frame_type type;
    uint32_t arity;
    size_t continuation_pc;
    size_t target_pc;
    size_t stack_height;
    
    label() = default;
    label(frame_type ft, uint32_t ar, size_t cont, size_t target, size_t height)
        : type(ft), arity(ar), continuation_pc(cont), target_pc(target), 
          stack_height(height) {}
};

/**
 * @brief WebAssembly Instruction Executor
 * 
 * Implements the stack-based execution model of WebAssembly.
 * Supports both interpretation and JIT-triggered compilation.
 */
class executor {
public:
    executor(instance_ptr inst, store& store);
    ~executor();
    
    // Disable copying
    executor(const executor&) = delete;
    executor& operator=(const executor&) = delete;
    
    // ============================================================================
    // Main execution
    // ============================================================================
    
    /**
     * @brief Execute a function with arguments
     */
    result execute(func_inst_ptr func, std::span<const value> args);
    
    /**
     * @brief Execute a module function by index
     */
    result execute(uint32_t func_idx, std::span<const value> args);
    
    /**
     * @brief Execute a function body (interpreter mode)
     */
    result execute_body(const func_body& body, std::span<const value> args);
    
    // ============================================================================
    // Instruction execution
    // ============================================================================
    
    /**
     * @brief Execute a single instruction
     * @return true to continue, false to stop
     */
    bool execute_instruction(const instruction& inst);
    
    /**
     * @brief Execute a sequence of instructions
     */
    void execute_instructions(const std::vector<instruction>& instructions);
    
    // ============================================================================
    // Stack operations
    // ============================================================================
    
    void push_value(const value& v) { value_stack_.push_back(v); }
    value pop_value() { 
        if (value_stack_.empty()) throw make_stack_overflow_trap();
        auto v = value_stack_.back(); 
        value_stack_.pop_back(); 
        return v;
    }
    
    value& top_value() { return value_stack_.back(); }
    const value& top_value() const { return value_stack_.back(); }
    
    void drop_values(size_t count) {
        for (size_t i = 0; i < count && !value_stack_.empty(); ++i) {
            value_stack_.pop_back();
        }
    }
    
    void dup_value(size_t idx) {
        value_stack_.push_back(value_stack_[value_stack_.size() - 1 - idx]);
    }
    
    size_t stack_height() const { return value_stack_.size(); }
    
    // ============================================================================
    // Control flow
    // ============================================================================
    
    void push_label(const label& lbl) { control_stack_.push_back(lbl); }
    label pop_label() { 
        auto lbl = control_stack_.back(); 
        control_stack_.pop_back(); 
        return lbl;
    }
    
    label& top_label() { return control_stack_.back(); }
    const label& top_label() const { return control_stack_.back(); }
    
    void push_frame(const frame& frm) { call_stack_.push_back(frm); }
    frame pop_frame() { 
        auto frm = call_stack_.back(); 
        call_stack_.pop_back(); 
        return frm;
    }
    
    frame& current_frame() { return call_stack_.back(); }
    const frame& current_frame() const { return call_stack_.back(); }
    
    // ============================================================================
    // Memory operations
    // ============================================================================
    
    template<typename T>
    T load_memory(uint32_t addr) {
        auto mem = inst_->get_mem();
        if (!mem || addr + sizeof(T) > mem->size()) {
            throw make_oob_memory_trap(addr, sizeof(T), mem ? mem->size() : 0);
        }
        T value{};
        std::memcpy(&value, mem->data_ptr() + addr, sizeof(T));
        return value;
    }
    
    template<typename T>
    void store_memory(uint32_t addr, T value) {
        auto mem = inst_->get_mem();
        if (!mem || addr + sizeof(T) > mem->size()) {
            throw make_oob_memory_trap(addr, sizeof(T), mem ? mem->size() : 0);
        }
        std::memcpy(mem->data_ptr() + addr, &value, sizeof(T));
    }
    
    // ============================================================================
    // Control instructions
    // ============================================================================
    
    void op_unreachable();
    void op_nop();
    void op_block(block_type bt);
    void op_loop(block_type bt);
    void op_if(block_type bt);
    void op_else();
    void op_end();
    void op_br(label_idx label);
    void op_br_if(label_idx label);
    void op_br_table(const std::vector<label_idx>& labels, label_idx default_label);
    void op_return();
    void op_call(func_idx idx);
    void op_call_indirect(type_idx type_idx, table_idx table_idx);
    
    // ============================================================================
    // Parametric instructions
    // ============================================================================
    
    void op_drop();
    void op_select();
    
    // ============================================================================
    // Local/Global instructions
    // ============================================================================
    
    void op_local_get(local_idx idx);
    void op_local_set(local_idx idx);
    void op_local_tee(local_idx idx);
    void op_global_get(global_idx idx);
    void op_global_set(global_idx idx);
    
    // ============================================================================
    // Table instructions
    // ============================================================================
    
    void op_table_get(table_idx idx);
    void op_table_set(table_idx idx);
    
    // ============================================================================
    // Memory instructions
    // ============================================================================
    
    void op_memory_size();
    void op_memory_grow();
    
    template<typename T>
    void op_load(uint32_t offset);
    
    template<typename T>
    void op_store(uint32_t offset);
    
    // ============================================================================
    // Numeric instructions
    // ============================================================================
    
    // I32
    void op_i32_const(int32_t val);
    void op_i32_eqz();
    void op_i32_eq();
    void op_i32_ne();
    void op_i32_lt_s();
    void op_i32_lt_u();
    void op_i32_gt_s();
    void op_i32_gt_u();
    void op_i32_le_s();
    void op_i32_le_u();
    void op_i32_ge_s();
    void op_i32_ge_u();
    void op_i32_clz();
    void op_i32_ctz();
    void op_i32_popcnt();
    void op_i32_add();
    void op_i32_sub();
    void op_i32_mul();
    void op_i32_div_s();
    void op_i32_div_u();
    void op_i32_rem_s();
    void op_i32_rem_u();
    void op_i32_and();
    void op_i32_or();
    void op_i32_xor();
    void op_i32_shl();
    void op_i32_shr_s();
    void op_i32_shr_u();
    void op_i32_rotl();
    void op_i32_rotr();
    
    // I64
    void op_i64_const(int64_t val);
    void op_i64_eqz();
    void op_i64_eq();
    void op_i64_ne();
    void op_i64_lt_s();
    void op_i64_lt_u();
    void op_i64_gt_s();
    void op_i64_gt_u();
    void op_i64_le_s();
    void op_i64_le_u();
    void op_i64_ge_s();
    void op_i64_ge_u();
    void op_i64_clz();
    void op_i64_ctz();
    void op_i64_popcnt();
    void op_i64_add();
    void op_i64_sub();
    void op_i64_mul();
    void op_i64_div_s();
    void op_i64_div_u();
    void op_i64_rem_s();
    void op_i64_rem_u();
    void op_i64_and();
    void op_i64_or();
    void op_i64_xor();
    void op_i64_shl();
    void op_i64_shr_s();
    void op_i64_shr_u();
    void op_i64_rotl();
    void op_i64_rotr();
    
    // F32
    void op_f32_const(float val);
    void op_f32_eq();
    void op_f32_ne();
    void op_f32_lt();
    void op_f32_gt();
    void op_f32_le();
    void op_f32_ge();
    void op_f32_abs();
    void op_f32_neg();
    void op_f32_ceil();
    void op_f32_floor();
    void op_f32_trunc();
    void op_f32_nearest();
    void op_f32_sqrt();
    void op_f32_add();
    void op_f32_sub();
    void op_f32_mul();
    void op_f32_div();
    void op_f32_min();
    void op_f32_max();
    void op_f32_copysign();
    
    // F64
    void op_f64_const(double val);
    void op_f64_eq();
    void op_f64_ne();
    void op_f64_lt();
    void op_f64_gt();
    void op_f64_le();
    void op_f64_ge();
    void op_f64_abs();
    void op_f64_neg();
    void op_f64_ceil();
    void op_f64_floor();
    void op_f64_trunc();
    void op_f64_nearest();
    void op_f64_sqrt();
    void op_f64_add();
    void op_f64_sub();
    void op_f64_mul();
    void op_f64_div();
    void op_f64_min();
    void op_f64_max();
    void op_f64_copysign();
    
    // Conversions
    void op_i32_wrap_i64();
    void op_i64_extend_i32_s();
    void op_i64_extend_i32_u();
    void op_f32_demote_f64();
    void op_f64_promote_f32();
    void op_i32_trunc_f32_s();
    void op_i32_trunc_f32_u();
    void op_i32_trunc_f64_s();
    void op_i32_trunc_f64_u();
    void op_i64_trunc_f32_s();
    void op_i64_trunc_f32_u();
    void op_i64_trunc_f64_s();
    void op_i64_trunc_f64_u();
    void op_f32_convert_i32_s();
    void op_f32_convert_i32_u();
    void op_f32_convert_i64_s();
    void op_f32_convert_i64_u();
    void op_f64_convert_i32_s();
    void op_f64_convert_i32_u();
    void op_f64_convert_i64_s();
    void op_f64_convert_i64_u();
    
    // Reference instructions
    void op_ref_null(val_type type);
    void op_ref_is_null();
    void op_ref_func(func_idx idx);
    
    // ============================================================================
    // Static execution helpers
    // ============================================================================
    
    /**
     * @brief Execute a function from an instance
     */
    static result execute(instance_ptr inst, func_inst_ptr func, std::span<const value> args) {
        executor exec(inst, inst->module() ? *inst->module().lock() : store{});
        return exec.execute(func, args);
    }
    
    static result execute(instance_ptr inst, uint32_t func_idx, std::span<const value> args) {
        auto func = inst->funcs()[func_idx];
        return execute(inst, func, args);
    }
    
private:
    instance_ptr inst_;
    store& store_;
    
    std::vector<value> value_stack_;
    std::vector<label> control_stack_;
    std::vector<frame> call_stack_;
    
    size_t instruction_count_ = 0;
    size_t max_instructions_ = 10000000; // 10 million max
    
    std::vector<value> locals_;
    
    // Cached pointers for performance
    module_ptr module_;
    std::vector<func_inst_ptr>& func_instances_;
    std::vector<table_inst_ptr>& table_instances_;
    std::vector<mem_inst_ptr>& mem_instances_;
    std::vector<global_inst_ptr>& global_instances_;
    
    void init_locals(const func_type& type, std::span<const value> args);
    void enter_block(const block_type& bt, size_t target_pc, frame_type ft);
    void exit_block();
    
    template<typename T>
    T get_labelArity(size_t idx) {
        return value_stack_[value_stack_.size() - 1 - idx].get<T>();
    }
};

/**
 * @brief Reference-based executor for convenience
 */
inline result execute(instance_ptr inst, func_inst_ptr func, std::span<const value> args) {
    return executor::execute(inst, func, args);
}

} // namespace nexuscore
