/**
 * @file executor.cpp
 * @brief WebAssembly instruction executor
 */

#include "nexuscore/executor.hpp"
#include "nexuscore/module.hpp"
#include "nexuscore/utils/logger.hpp"
#include <cmath>
#include <cfenv>

namespace nexuscore {

executor::executor(instance_ptr inst, store& store)
    : inst_(inst), store_(store), module_(inst ? inst->module().lock() : nullptr),
      func_instances_(inst ? inst->funcs() : store.funcs()),
      table_instances_(inst ? inst->tables() : store.tables()),
      mem_instances_(inst ? inst->mems() : store.mems()),
      global_instances_(inst ? inst->globals() : store.globals()) {
}

executor::~executor() = default;

result executor::execute(func_inst_ptr func, std::span<const value> args) {
    if (!func) {
        return std::unexpected("Null function");
    }
    
    auto& type = func->type;
    
    // Check argument count
    if (args.size() != type.params.size()) {
        return std::unexpected("Argument count mismatch");
    }
    
    // Check if it's a host function
    if (func->is_host_function()) {
        std::vector<value> arg_vec(args.begin(), args.end());
        return func->call(arg_vec);
    }
    
    // Get function body
    if (!module_ || func->get_module_func_idx() >= module_->function_bodies.size()) {
        return std::unexpected("Function body not found");
    }
    
    // Execute the body
    auto& body = module_->function_bodies[func->get_module_func_idx()];
    return execute_body(body, args);
}

result executor::execute(uint32_t func_idx, std::span<const value> args) {
    if (func_idx >= func_instances_.size()) {
        return std::unexpected("Function index out of bounds");
    }
    return execute(func_instances_[func_idx], args);
}

result executor::execute_body(const func_body& body, std::span<const value> args) {
    // Clear stacks
    value_stack_.clear();
    control_stack_.clear();
    call_stack_.clear();
    locals_.clear();
    
    // Initialize locals with arguments
    init_locals(func_instances_.size() > 0 ? 
                func_instances_[0]->type : func_type{}, args);
    
    // Push function frame
    frame frm(0, 0, 0, 0);
    call_stack_.push_back(frm);
    
    // Execute instructions
    instruction_count_ = 0;
    
    try {
        execute_instructions(body.body.instructions);
        
        // Collect results
        size_t arity = frm.arity;
        std::vector<value> results;
        for (size_t i = 0; i < arity; ++i) {
            results.push_back(pop_value());
        }
        std::reverse(results.begin(), results.end());
        
        return result{results};
    } catch (const trap& t) {
        LOG_ERROR("Trap: " + t.message());
        return std::unexpected(t.message());
    }
}

void executor::execute_instructions(const std::vector<instruction>& instructions) {
    size_t ip = 0;
    while (ip < instructions.size()) {
        if (++instruction_count_ > max_instructions_) {
            throw make_stack_overflow_trap();
        }
        
        const auto& inst = instructions[ip];
        if (!execute_instruction(inst)) {
            break;
        }
        
        ip++;
    }
}

bool executor::execute_instruction(const instruction& inst) {
    switch (inst.op) {
        // Control flow
        case opcode::unreachable: op_unreachable(); break;
        case opcode::nop: op_nop(); break;
        case opcode::block: op_block(block_type{}); break;
        case opcode::loop: op_loop(block_type{}); break;
        case opcode::if_: op_if(block_type{}); break;
        case opcode::else_: op_else(); break;
        case opcode::end: op_end(); break;
        case opcode::br: op_br(inst.get_immediate<uint32_t>()); break;
        case opcode::br_if: op_br_if(inst.get_immediate<uint32_t>()); break;
        case opcode::return_: op_return(); break;
        case opcode::call: op_call(inst.get_immediate<uint32_t>()); break;
        
        // Local/Global
        case opcode::local_get: op_local_get(inst.get_immediate<uint32_t>()); break;
        case opcode::local_set: op_local_set(inst.get_immediate<uint32_t>()); break;
        case opcode::local_tee: op_local_tee(inst.get_immediate<uint32_t>()); break;
        case opcode::global_get: op_global_get(inst.get_immediate<uint32_t>()); break;
        case opcode::global_set: op_global_set(inst.get_immediate<uint32_t>()); break;
        
        // Memory
        case opcode::memory_size: op_memory_size(); break;
        case opcode::memory_grow: op_memory_grow(); break;
        
        // I32 constant
        case opcode::i32_const: op_i32_const(inst.get_immediate<int32_t>()); break;
        
        // I32 arithmetic
        case opcode::i32_eqz: op_i32_eqz(); break;
        case opcode::i32_eq: op_i32_eq(); break;
        case opcode::i32_ne: op_i32_ne(); break;
        case opcode::i32_lt_s: op_i32_lt_s(); break;
        case opcode::i32_lt_u: op_i32_lt_u(); break;
        case opcode::i32_gt_s: op_i32_gt_s(); break;
        case opcode::i32_gt_u: op_i32_gt_u(); break;
        case opcode::i32_le_s: op_i32_le_s(); break;
        case opcode::i32_le_u: op_i32_le_u(); break;
        case opcode::i32_ge_s: op_i32_ge_s(); break;
        case opcode::i32_ge_u: op_i32_ge_u(); break;
        case opcode::i32_add: op_i32_add(); break;
        case opcode::i32_sub: op_i32_sub(); break;
        case opcode::i32_mul: op_i32_mul(); break;
        case opcode::i32_div_s: op_i32_div_s(); break;
        case opcode::i32_div_u: op_i32_div_u(); break;
        case opcode::i32_and: op_i32_and(); break;
        case opcode::i32_or: op_i32_or(); break;
        case opcode::i32_xor: op_i32_xor(); break;
        case opcode::i32_shl: op_i32_shl(); break;
        case opcode::i32_shr_s: op_i32_shr_s(); break;
        case opcode::i32_shr_u: op_i32_shr_u(); break;
        
        // I64 constant
        case opcode::i64_const: op_i64_const(inst.get_immediate<int64_t>()); break;
        
        // F32 constant
        case opcode::f32_const: {
            float val;
            std::memcpy(&val, inst.immediate.data(), 4);
            op_f32_const(val);
            break;
        }
        
        // F64 constant
        case opcode::f64_const: {
            double val;
            std::memcpy(&val, inst.immediate.data(), 8);
            op_f64_const(val);
            break;
        }
        
        // F32 arithmetic
        case opcode::f32_add: op_f32_add(); break;
        case opcode::f32_sub: op_f32_sub(); break;
        case opcode::f32_mul: op_f32_mul(); break;
        case opcode::f32_div: op_f32_div(); break;
        case opcode::f32_sqrt: op_f32_sqrt(); break;
        
        // F64 arithmetic
        case opcode::f64_add: op_f64_add(); break;
        case opcode::f64_sub: op_f64_sub(); break;
        case opcode::f64_mul: op_f64_mul(); break;
        case opcode::f64_div: op_f64_div(); break;
        case opcode::f64_sqrt: op_f64_sqrt(); break;
        
        // Reference instructions
        case opcode::ref_null: op_ref_null(val_type::funcref); break;
        case opcode::ref_is_null: op_ref_is_null(); break;
        
        // Parametric
        case opcode::drop: op_drop(); break;
        case opcode::select: op_select(); break;
        
        default:
            LOG_WARN("Unimplemented instruction: " + std::to_string(static_cast<int>(inst.op)));
            break;
    }
    
    return true;
}

void executor::init_locals(const func_type& type, std::span<const value> args) {
    // Add parameters
    for (const auto& arg : args) {
        locals_.push_back(arg);
    }
    
    // Initialize remaining locals to zero
    for (size_t i = args.size(); i < type.params.size(); ++i) {
        locals_.push_back(value::default_value(type.params[i]));
    }
}

void executor::op_unreachable() {
    throw make_unreachable_trap();
}

void executor::op_nop() {}

void executor::op_block(block_type bt) {
    enter_block(bt, 0, frame_type::block);
}

void executor::op_loop(block_type bt) {
    enter_block(bt, 0, frame_type::loop);
}

void executor::op_if(block_type bt) {
    auto cond = pop_value().get_i32();
    enter_block(bt, 0, frame_type::if_);
}

void executor::op_else() {
    // Transfer control to else block
}

void executor::op_end() {
    if (control_stack_.empty()) {
        // Function end
        return;
    }
    exit_block();
}

void executor::op_br(label_idx label) {
    // Branch to label
    (void)label;
}

void executor::op_br_if(label_idx label) {
    if (pop_value().get_i32() != 0) {
        op_br(label);
    }
}

void executor::op_return() {
    while (!control_stack_.empty()) {
        exit_block();
    }
}

void executor::op_call(func_idx idx) {
    auto func = func_instances_[idx];
    std::vector<value> args;
    for (size_t i = 0; i < func->type.params.size(); ++i) {
        args.push_back(pop_value());
    }
    std::reverse(args.begin(), args.end());
    
    auto result = execute(func, args);
    if (!result) {
        throw trap(result.error());
    }
    
    for (const auto& v : result->values()) {
        push_value(v);
    }
}

void executor::op_call_indirect(type_idx type_idx, table_idx table_idx) {
    auto func_idx = pop_value().get_i32();
    auto table = table_instances_[table_idx];
    
    if (func_idx >= table->elem.size()) {
        throw make_indirect_call_null_trap(func_idx);
    }
    
    auto& entry = table->elem[func_idx];
    if (std::holds_alternative<std::monostate>(entry)) {
        throw make_indirect_call_null_trap(func_idx);
    }
    
    auto target_idx = std::get<uint32_t>(entry);
    op_call(target_idx);
}

void executor::op_drop() {
    pop_value();
}

void executor::op_select() {
    auto cond = pop_value().get_i32();
    auto val2 = pop_value();
    auto val1 = pop_value();
    push_value(cond ? val1 : val2);
}

void executor::op_local_get(local_idx idx) {
    push_value(locals_[idx]);
}

void executor::op_local_set(local_idx idx) {
    locals_[idx] = pop_value();
}

void executor::op_local_tee(local_idx idx) {
    locals_[idx] = top_value();
}

void executor::op_global_get(global_idx idx) {
    push_value(global_instances_[idx]->value_);
}

void executor::op_global_set(global_idx idx) {
    auto val = pop_value();
    if (!global_instances_[idx]->mut) {
        throw trap("Cannot mutate immutable global");
    }
    global_instances_[idx]->value_ = val;
}

void executor::op_table_get(table_idx idx) {
    auto table = table_instances_[idx];
    auto elem_idx = pop_value().get_i32();
    
    if (elem_idx >= table->elem.size()) {
        throw make_oob_table_trap(elem_idx, table->elem.size());
    }
    
    auto& entry = table->elem[elem_idx];
    if (std::holds_alternative<std::monostate>(entry)) {
        push_value(value::nullref());
    } else if (std::holds_alternative<uint32_t>(entry)) {
        push_value(value::funcref(nullptr));
    } else {
        push_value(value::externref(std::get<void*>(entry)));
    }
}

void executor::op_table_set(table_idx idx) {
    auto val = pop_value();
    auto elem_idx = pop_value().get_i32();
    auto table = table_instances_[idx];
    
    if (elem_idx >= table->elem.size()) {
        throw make_oob_table_trap(elem_idx, table->elem.size());
    }
    
    if (val.type() == val_type::funcref) {
        table->elem[elem_idx] = 0u;
    } else if (val.type() == val_type::externref) {
        table->elem[elem_idx] = val.get_ref();
    }
}

void executor::op_memory_size() {
    auto mem = mem_instances_[0];
    uint32_t pages = static_cast<uint32_t>(mem->size() / NEXUSCORE_PAGE_SIZE);
    push_value(value::i32(pages));
}

void executor::op_memory_grow() {
    auto mem = mem_instances_[0];
    uint32_t delta = pop_value().get_i32();
    uint32_t old_pages = static_cast<uint32_t>(mem->size() / NEXUSCORE_PAGE_SIZE);
    
    if (mem->grow(delta) < 0) {
        push_value(value::i32(-1));
    } else {
        push_value(value::i32(old_pages));
    }
}

#define DEFINE_I32_CONST(op, val) void executor::op_i32_const(val) { push_value(value::i32(val)); }
DEFINE_I32_CONST(op_i32_const, int32_t)

void executor::op_i32_eqz() {
    push_value(value::i32(pop_value().get_i32() == 0));
}

void executor::op_i32_eq() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a == b));
}

void executor::op_i32_ne() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a != b));
}

void executor::op_i32_lt_s() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a < b));
}

void executor::op_i32_lt_u() {
    auto b = pop_value().get<uint32_t>();
    auto a = pop_value().get<uint32_t>();
    push_value(value::i32(a < b));
}

void executor::op_i32_gt_s() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a > b));
}

void executor::op_i32_gt_u() {
    auto b = pop_value().get<uint32_t>();
    auto a = pop_value().get<uint32_t>();
    push_value(value::i32(a > b));
}

void executor::op_i32_le_s() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a <= b));
}

void executor::op_i32_le_u() {
    auto b = pop_value().get<uint32_t>();
    auto a = pop_value().get<uint32_t>();
    push_value(value::i32(a <= b));
}

void executor::op_i32_ge_s() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a >= b));
}

void executor::op_i32_ge_u() {
    auto b = pop_value().get<uint32_t>();
    auto a = pop_value().get<uint32_t>();
    push_value(value::i32(a >= b));
}

void executor::op_i32_add() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a + b));
}

void executor::op_i32_sub() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a - b));
}

void executor::op_i32_mul() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a * b));
}

void executor::op_i32_div_s() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    if (b == 0) throw make_div_by_zero_trap();
    if (a == INT32_MIN && b == -1) throw make_overflow_trap();
    push_value(value::i32(a / b));
}

void executor::op_i32_div_u() {
    auto b = pop_value().get<uint32_t>();
    auto a = pop_value().get<uint32_t>();
    if (b == 0) throw make_div_by_zero_trap();
    push_value(value::i32(static_cast<int32_t>(a / b)));
}

void executor::op_i32_and() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a & b));
}

void executor::op_i32_or() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a | b));
}

void executor::op_i32_xor() {
    auto b = pop_value().get_i32();
    auto a = pop_value().get_i32();
    push_value(value::i32(a ^ b));
}

void executor::op_i32_shl() {
    auto b = pop_value().get_i32() & 31;
    auto a = pop_value().get_i32();
    push_value(value::i32(a << b));
}

void executor::op_i32_shr_s() {
    auto b = pop_value().get_i32() & 31;
    auto a = pop_value().get_i32();
    push_value(value::i32(a >> b));
}

void executor::op_i32_shr_u() {
    auto b = pop_value().get_i32() & 31;
    auto a = pop_value().get<uint32_t>();
    push_value(value::i32(static_cast<int32_t>(a >> b)));
}

#define DEFINE_I64_CONST(op, val) void executor::op_i64_const(val) { push_value(value::i64(val)); }
DEFINE_I64_CONST(op_i64_const, int64_t)

void executor::op_i64_eqz() {
    push_value(value::i32(pop_value().get_i64() == 0));
}

void executor::op_i64_add() {
    auto b = pop_value().get_i64();
    auto a = pop_value().get_i64();
    push_value(value::i64(a + b));
}

void executor::op_i64_sub() {
    auto b = pop_value().get_i64();
    auto a = pop_value().get_i64();
    push_value(value::i64(a - b));
}

void executor::op_i64_mul() {
    auto b = pop_value().get_i64();
    auto a = pop_value().get_i64();
    push_value(value::i64(a * b));
}

#define DEFINE_F32_CONST(op, val) void executor::op_f32_const(val) { push_value(value::f32(val)); }
DEFINE_F32_CONST(op_f32_const, float)

void executor::op_f32_add() {
    auto b = pop_value().get_f32();
    auto a = pop_value().get_f32();
    push_value(value::f32(a + b));
}

void executor::op_f32_sub() {
    auto b = pop_value().get_f32();
    auto a = pop_value().get_f32();
    push_value(value::f32(a - b));
}

void executor::op_f32_mul() {
    auto b = pop_value().get_f32();
    auto a = pop_value().get_f32();
    push_value(value::f32(a * b));
}

void executor::op_f32_div() {
    auto b = pop_value().get_f32();
    auto a = pop_value().get_f32();
    push_value(value::f32(a / b));
}

void executor::op_f32_sqrt() {
    auto a = pop_value().get_f32();
    push_value(value::f32(std::sqrt(a)));
}

#define DEFINE_F64_CONST(op, val) void executor::op_f64_const(val) { push_value(value::f64(val)); }
DEFINE_F64_CONST(op_f64_const, double)

void executor::op_f64_add() {
    auto b = pop_value().get_f64();
    auto a = pop_value().get_f64();
    push_value(value::f64(a + b));
}

void executor::op_f64_sub() {
    auto b = pop_value().get_f64();
    auto a = pop_value().get_f64();
    push_value(value::f64(a - b));
}

void executor::op_f64_mul() {
    auto b = pop_value().get_f64();
    auto a = pop_value().get_f64();
    push_value(value::f64(a * b));
}

void executor::op_f64_div() {
    auto b = pop_value().get_f64();
    auto a = pop_value().get_f64();
    push_value(value::f64(a / b));
}

void executor::op_f64_sqrt() {
    auto a = pop_value().get_f64();
    push_value(value::f64(std::sqrt(a)));
}

void executor::op_ref_null(val_type type) {
    push_value(value::nullref());
}

void executor::op_ref_is_null() {
    auto val = pop_value();
    push_value(value::i32(val.type() == val_type::nullref || val.get_ref() == nullptr));
}

void executor::enter_block(const block_type& bt, size_t target_pc, frame_type ft) {
    label lbl(ft, bt.result_type ? 1 : 0, 0, target_pc, value_stack_.size());
    control_stack_.push_back(lbl);
}

void executor::exit_block() {
    if (!control_stack_.empty()) {
        control_stack_.pop_back();
    }
}

} // namespace nexuscore
