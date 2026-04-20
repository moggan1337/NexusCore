#pragma once

/**
 * @file trap.hpp
 * @brief WebAssembly trap and exception handling
 */

#include "types.hpp"
#include <stdexcept>
#include <string>
#include <variant>

namespace nexuscore {

/**
 * @brief Represents a WebAssembly trap (unrecoverable error)
 * 
 * Traps occur when WebAssembly code encounters an unrecoverable error
 * such as division by zero, out-of-bounds memory access, or hitting
 * an unreachable instruction.
 */
class trap : public std::exception {
public:
    trap() : std::exception(), type_(trap_type::unknown), message_("Unknown trap") {}
    
    explicit trap(const std::string& msg, trap_type type = trap_type::unknown) 
        : std::exception(), type_(type), message_(msg) {}
    
    explicit trap(trap_type type) : std::exception(), type_(type), message_(trap_type_name(type)) {}
    
    trap(trap_type type, const std::string& msg) 
        : std::exception(), type_(type), message_(msg) {}
    
    const char* what() const noexcept override {
        return message_.c_str();
    }
    
    trap_type type() const { return type_; }
    const std::string& message() const { return message_; }
    
    static const char* trap_type_name(trap_type type) {
        switch (type) {
            case trap_type::unreachable: return "unreachable";
            case trap_type::stack_overflow: return "stack overflow";
            case trap_type::integer_division_by_zero: return "integer division by zero";
            case trap_type::invalid_conversion: return "invalid conversion";
            case trap_type::integer_overflow: return "integer overflow";
            case trap_type::out_of_bounds_memory: return "out of bounds memory access";
            case trap_type::out_of_bounds_table: return "out of bounds table access";
            case trap_type::indirect_call_null: return "indirect call to null";
            case trap_type::indirect_call_type_mismatch: return "indirect call type mismatch";
            case trap_type::uninitialized_element: return "uninitialized element";
            case trap_type::uninitialized_global: return "uninitialized global";
            case trap_type::null_reference: return "null reference";
            case trap_type::division_by_zero: return "division by zero";
            case trap_type::remainder_by_zero: return "remainder by zero";
            case trap_type::atomic_wait: return "atomic wait failed";
            case trap_type::wake: return "wake failed";
            default: return "unknown trap";
        }
    }
    
private:
    trap_type type_;
    std::string message_;
};

/**
 * @brief WebAssembly exception types
 */
enum class trap_type {
    unknown = 0,
    unreachable,
    stack_overflow,
    integer_division_by_zero,
    invalid_conversion,
    integer_overflow,
    out_of_bounds_memory,
    out_of_bounds_table,
    indirect_call_null,
    indirect_call_type_mismatch,
    uninitialized_element,
    uninitialized_global,
    null_reference,
    division_by_zero,
    remainder_by_zero,
    atomic_wait,
    wake,
};

/**
 * @brief Exception information for WASM exception proposal
 */
struct exception_info {
    uint32_t tag_index;
    std::vector<uint8_t> payload;
    
    exception_info() : tag_index(0) {}
    exception_info(uint32_t tag, std::vector<uint8_t> data)
        : tag_index(tag), payload(std::move(data)) {}
};

/**
 * @brief Stack frame information for debugging
 */
struct stack_frame_info {
    uint32_t func_index;
    std::string func_name;
    size_t instruction_offset;
    std::vector<value> locals;
    
    std::string to_string() const {
        std::string result = "Function: " + func_name + " (index " + std::to_string(func_index) + ")\n";
        result += "  Instruction offset: " + std::to_string(instruction_offset) + "\n";
        if (!locals.empty()) {
            result += "  Locals:\n";
            for (size_t i = 0; i < locals.size(); ++i) {
                result += "    [" + std::to_string(i) + "] = " + std::to_string(locals[i].bits()) + "\n";
            }
        }
        return result;
    }
};

/**
 * @brief Stack trace for debugging
 */
class stack_trace {
public:
    stack_trace() = default;
    
    void add_frame(const stack_frame_info& frame) {
        frames_.push_back(frame);
    }
    
    const std::vector<stack_frame_info>& frames() const { return frames_; }
    
    std::string to_string() const {
        std::string result = "Stack trace:\n";
        for (auto it = frames_.rbegin(); it != frames_.rend(); ++it) {
            result += "  " + it->to_string();
        }
        return result;
    }
    
private:
    std::vector<stack_frame_info> frames_;
};

/**
 * @brief Helper to create specific trap types
 */
[[nodiscard]] inline trap make_trap(trap_type type) {
    return trap(type);
}

[[nodiscard]] inline trap make_trap(const std::string& message, trap_type type = trap_type::unknown) {
    return trap(type, message);
}

[[nodiscard]] inline trap make_unreachable_trap(const std::string& context = "") {
    if (context.empty()) {
        return make_trap(trap_type::unreachable);
    }
    return trap("unreachable executed: " + context, trap_type::unreachable);
}

[[nodiscard]] inline trap make_stack_overflow_trap() {
    return make_trap(trap_type::stack_overflow);
}

[[nodiscard]] inline trap make_div_by_zero_trap() {
    return make_trap(trap_type::integer_division_by_zero);
}

[[nodiscard]] inline trap make_invalid_conversion_trap() {
    return make_trap(trap_type::invalid_conversion);
}

[[nodiscard]] inline trap make_overflow_trap() {
    return make_trap(trap_type::integer_overflow);
}

[[nodiscard]] inline trap make_oob_memory_trap(uint32_t offset, size_t size, size_t mem_size) {
    return trap("out of bounds memory access: offset " + std::to_string(offset) + 
                ", size " + std::to_string(size) + ", memory size " + std::to_string(mem_size),
                trap_type::out_of_bounds_memory);
}

[[nodiscard]] inline trap make_oob_table_trap(uint32_t index, size_t table_size) {
    return trap("out of bounds table access: index " + std::to_string(index) + 
                ", table size " + std::to_string(table_size),
                trap_type::out_of_bounds_table);
}

[[nodiscard]] inline trap make_indirect_call_null_trap(uint32_t index) {
    return trap("indirect call to null: table index " + std::to_string(index),
                trap_type::indirect_call_null);
}

[[nodiscard]] inline trap make_indirect_call_type_mismatch(uint32_t expected, uint32_t actual) {
    return trap("indirect call type mismatch: expected type " + std::to_string(expected) +
                ", got type " + std::to_string(actual),
                trap_type::indirect_call_type_mismatch);
}

} // namespace nexuscore
