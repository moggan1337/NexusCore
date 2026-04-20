/**
 * @file aarch64_backend.cpp
 * @brief ARM64/AArch64 JIT backend implementation
 */

#include "nexuscore/jit/aarch64_backend.hpp"
#include "nexuscore/utils/logger.hpp"
#include <sys/mman.h>
#include <cstring>

namespace nexuscore::jit {

int aarch64_label::next_id_ = 0;

// ============================================================================
// AArch64 emitter implementation
// ============================================================================

aarch64_emitter::aarch64_emitter(void* buffer, size_t size)
    : buffer_(buffer), size_(size) {}

void aarch64_emitter::emit_raw(uint32_t instr) {
    if (pos_ + 4 <= size_) {
        std::memcpy(static_cast<uint8_t*>(buffer_) + pos_, &instr, 4);
        pos_ += 4;
    }
}

void aarch64_emitter::emit_raw_64(uint64_t instr) {
    if (pos_ + 8 <= size_) {
        std::memcpy(static_cast<uint8_t*>(buffer_) + pos_, &instr, 8);
        pos_ += 8;
    }
}

int aarch64_emitter::reg_num(aarch64_reg r) {
    return static_cast<int>(r) & 31;
}

bool aarch64_emitter::is_zero_reg(aarch64_reg r) {
    return r == aarch64_reg::xzr || r == aarch64_reg::wzr;
}

bool aarch64_emitter::is_sp(aarch64_reg r) {
    return r == aarch64_reg::sp || r == aarch64_reg::wsp;
}

bool aarch64_emitter::is_64bit(aarch64_reg r) {
    return r >= aarch64_reg::x0 && r <= aarch64_reg::xzr;
}

void aarch64_emitter::emit_mov(aarch64_reg dest, aarch64_reg src, int size) {
    if (size == 8 || size == 4) {
        // ORR Xd, XZR, Xm (or Wd, WZR, Wm)
        uint32_t reg_d = reg_num(dest);
        uint32_t reg_m = reg_num(src);
        uint32_t reg_n = 31; // XZR/WZR
        
        uint32_t instr = 0xAA0003E0;
        instr |= (reg_n << 5) | (reg_m << 16) | (reg_d << 0);
        emit_raw(instr);
    }
}

void aarch64_emitter::emit_mov_imm(aarch64_reg dest, int64_t imm, int size) {
    if (size == 8) {
        // MOVZ Xd, #imm16
        uint32_t reg_d = reg_num(dest);
        uint32_t hw = 0;
        uint64_t val = static_cast<uint64_t>(imm);
        
        if (val > 0xFFFF) {
            // Use MOVZ + MOVK sequence
            hw = (val >> 16) & 0x3;
            val &= 0xFFFF;
        }
        
        uint32_t instr = 0xD2800000;
        instr |= (hw << 21) | (reg_d << 0) | (val << 5);
        emit_raw(instr);
    } else if (size == 4) {
        // MOVZ Wd, #imm16
        uint32_t reg_d = reg_num(dest);
        uint32_t hw = 0;
        uint32_t val = static_cast<uint32_t>(imm);
        
        if (val > 0xFFFF) {
            hw = (val >> 16) & 0x3;
            val &= 0xFFFF;
        }
        
        uint32_t instr = 0x12800000;
        instr |= (hw << 21) | (reg_d << 0) | (val << 5);
        emit_raw(instr);
    }
}

void aarch64_emitter::emit_add(aarch64_reg dest, aarch64_reg src1, aarch64_reg src2, int size) {
    uint32_t reg_d = reg_num(dest);
    uint32_t reg_n = reg_num(src1);
    uint32_t reg_m = reg_num(src2);
    
    // ADD Xd, Xn, Xm
    uint32_t instr = 0x8B000000;
    instr |= (reg_n << 5) | (reg_m << 16) | (reg_d << 0);
    emit_raw(instr);
}

void aarch64_emitter::emit_add_imm(aarch64_reg dest, aarch64_reg src, int64_t imm, int size) {
    uint32_t reg_d = reg_num(dest);
    uint32_t reg_n = reg_num(src);
    
    // ADD Xd, Xn, #imm
    uint32_t instr = 0x91000000;
    instr |= (reg_n << 5) | (reg_d << 0) | ((imm & 0xFFF) << 10);
    emit_raw(instr);
}

void aarch64_emitter::emit_sub(aarch64_reg dest, aarch64_reg src1, aarch64_reg src2, int size) {
    uint32_t reg_d = reg_num(dest);
    uint32_t reg_n = reg_num(src1);
    uint32_t reg_m = reg_num(src2);
    
    // SUB Xd, Xn, Xm
    uint32_t instr = 0xCB000000;
    instr |= (reg_n << 5) | (reg_m << 16) | (reg_d << 0);
    emit_raw(instr);
}

void aarch64_emitter::emit_load(aarch64_reg dest, aarch64_reg base, int64_t offset, int size) {
    uint32_t reg_d = reg_num(dest);
    uint32_t reg_n = reg_num(base);
    
    // LDR Xd, [Xn, #offset]
    uint32_t instr = 0xF9400000;
    instr |= (reg_n << 5) | (reg_d << 0);
    
    // Encode offset in simm12 (scaled by size)
    uint32_t scaled_offset = static_cast<uint32_t>(offset / size);
    if (size == 8) instr |= 1 << 30;
    else if (size == 4) instr |= 0 << 30;
    
    instr |= ((scaled_offset & 0xFFF) << 10);
    emit_raw(instr);
}

void aarch64_emitter::emit_store(aarch64_reg src, aarch64_reg base, int64_t offset, int size) {
    uint32_t reg_t = reg_num(src);
    uint32_t reg_n = reg_num(base);
    
    // STR Xt, [Xn, #offset]
    uint32_t instr = 0xF9000000;
    instr |= (reg_n << 5) | (reg_t << 0);
    
    uint32_t scaled_offset = static_cast<uint32_t>(offset / size);
    instr |= ((scaled_offset & 0xFFF) << 10);
    emit_raw(instr);
}

void aarch64_emitter::emit_br(aarch64_reg target) {
    uint32_t reg_n = reg_num(target);
    uint32_t instr = 0xD61F0000;
    instr |= (reg_n << 0);
    emit_raw(instr);
}

void aarch64_emitter::emit_ret() {
    // RET X30
    uint32_t instr = 0xD65F03C0;
    emit_raw(instr);
}

void aarch64_emitter::emit_b(aarch64_label& label) {
    // Placeholder - will be patched
    pending_patches_.push_back({pos_, &label});
    emit_imm26(0); // Will be filled with offset
}

void aarch64_emitter::emit_call(void* target) {
    // Calculate offset
    uintptr_t target_addr = reinterpret_cast<uintptr_t>(target);
    uintptr_t current_addr = reinterpret_cast<uintptr_t>(buffer_) + pos_;
    int64_t offset = target_addr - current_addr;
    
    // BL offset
    uint32_t instr = 0x94000000;
    uint32_t imm26 = static_cast<uint32_t>(offset / 4);
    instr |= (imm26 & 0x3FFFFFF);
    emit_raw(instr);
}

void aarch64_emitter::emit_prologue(int locals_size) {
    // STP X29, X30, [SP, #-16]!
    uint32_t instr = 0xA9BF7BFD;
    emit_raw(instr);
    
    // MOV X29, SP
    emit_raw(0x910003FD);
    
    // Reserve space for locals
    if (locals_size > 0) {
        emit_sub(aarch64_reg::sp, aarch64_reg::sp, aarch64_reg::xzr, 8);
        // Immediate subtraction
        uint32_t sub_instr = 0xD1000FFE;
        sub_instr |= ((locals_size & 0xFFF) << 10);
        emit_raw(sub_instr);
    }
}

void aarch64_emitter::emit_epilogue() {
    // MOV SP, X29
    emit_raw(0x910003FD);
    
    // LDP X29, X30, [SP], #16
    emit_raw(0xA8C17BFD);
    
    emit_ret();
}

void aarch64_emitter::emit_nop() {
    emit_raw(0xD503201F);
}

void aarch64_emitter::emit_trap() {
    // BRK #0
    emit_raw(0xD4200000);
}

void aarch64_emitter::align(size_t alignment, uint8_t) {
    size_t mod = pos_ % alignment;
    if (mod != 0) {
        size_t padding = alignment - mod;
        for (size_t i = 0; i < padding; i += 4) {
            emit_nop();
        }
    }
}

std::vector<uint8_t> aarch64_emitter::get_code() const {
    return std::vector<uint8_t>(
        static_cast<const uint8_t*>(buffer_),
        static_cast<const uint8_t*>(buffer_) + pos_
    );
}

// ============================================================================
// AArch64 backend implementation
// ============================================================================

aarch64_backend::aarch64_backend() {
    constexpr size_t code_buffer_size = 64 * 1024;
    code_buffer_ = mmap(nullptr, code_buffer_size,
                        PROT_READ | PROT_WRITE | PROT_EXEC,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    code_buffer_size_ = code_buffer_size;
    
    emitter_ = std::make_unique<aarch64_emitter>(code_buffer_, code_buffer_size);
    allocator_ = std::make_unique<aarch64_register_allocator>();
}

aarch64_backend::~aarch64_backend() {
    if (code_buffer_) {
        munmap(code_buffer_, 64 * 1024);
    }
}

result<compiled_function_ptr> aarch64_backend::compile(const func_body& body,
                                                       const func_type& type,
                                                       module_ptr mod,
                                                       instance_ptr inst,
                                                       tier compilation_tier) {
    auto compiled = std::make_shared<compiled_function>();
    compiled->compilation_tier = compilation_tier;
    
    // Calculate stack space needed
    int locals_size = 0;
    for (auto vt : body.local_types) {
        locals_size += val_type_size(vt);
    }
    
    // Emit prologue
    emit_prologue(type);
    
    // Emit instructions
    for (const auto& inst : body.body.instructions) {
        emit_instruction(inst);
    }
    
    // Emit epilogue
    emit_epilogue();
    
    compiled->code_ptr = emitter_->current_address();
    compiled->code_size = emitter_->position();
    
    // Flush instruction cache
    __builtin___clear_cache(
        static_cast<char*>(code_buffer_),
        static_cast<char*>(code_buffer_) + compiled->code_size
    );
    
    LOG_DEBUG("Compiled AArch64 function: " + std::to_string(compiled->code_size) + " bytes");
    
    return compiled;
}

void aarch64_backend::emit_prologue(const func_type&) {
    // STP X19, X20, [SP, #-16]!
    emitter_->emit_raw(0xA9BF53F3);
    // STP X21, X22, [SP, #-16]!
    emitter_->emit_raw(0xA9BF6BF5);
    // STP X23, X24, [SP, #-16]!
    emitter_->emit_raw(0xA9BF7BF7);
}

void aarch64_backend::emit_epilogue(const func_type&) {
    // LDP X23, X24, [SP], #16
    emitter_->emit_raw(0xA8C17BFF);
    // LDP X21, X22, [SP], #16
    emitter_->emit_raw(0xA8C16BFF);
    // LDP X19, X20, [SP], #16
    emitter_->emit_raw(0xA8C153FF);
    
    emitter_->emit_ret();
}

void aarch64_backend::emit_instruction(const instruction& inst) {
    switch (inst.op) {
        case opcode::unreachable:
            emitter_->emit_trap();
            break;
            
        case opcode::nop:
            emitter_->emit_nop();
            break;
            
        case opcode::i32_const: {
            int32_t val = inst.get_immediate<int32_t>();
            emitter_->emit_mov_imm(aarch64_reg::w0, val, 4);
            // Push to stack
            emitter_->emit_raw(0xB9001FE0); // STR W0, [SP, #-16]!
            break;
        }
        
        case opcode::i64_const: {
            int64_t val = inst.get_immediate<int64_t>();
            emitter_->emit_mov_imm(aarch64_reg::x0, val, 8);
            // Push to stack
            emitter_->emit_raw(0xF9001FE0); // STR X0, [SP, #-16]!
            break;
        }
        
        case opcode::i32_add: {
            // Pop second operand
            emitter_->emit_raw(0xF84087E0); // LDR X0, [SP], #8
            // Add to top of stack
            emitter_->emit_raw(0xB8408FE0); // LDR W0, [SP]
            emitter_->emit_raw(0x0B0083E0); // ADD W0, W0, W0
            emitter_->emit_raw(0xB9000FE0); // STR W0, [SP]
            break;
        }
        
        case opcode::drop: {
            emitter_->emit_raw(0xF8423FE0); // LDR XZR, [SP], #8
            break;
        }
        
        default:
            LOG_DEBUG("Unimplemented AArch64 instruction");
            break;
    }
}

int aarch64_backend::get_operand_size(val_type type) {
    switch (type) {
        case val_type::i32:
        case val_type::f32:
            return 4;
        case val_type::i64:
        case val_type::f64:
            return 8;
        case val_type::v128:
            return 16;
        default:
            return 0;
    }
}

// ============================================================================
// AArch64 register allocator implementation
// ============================================================================

aarch64_register_allocator::aarch64_register_allocator() : stack_offset_(0) {}

aarch64_reg aarch64_register_allocator::allocate(val_type type) {
    // Use x0-x7 for allocation (caller-saved)
    static aarch64_reg regs[] = {
        aarch64_reg::x0, aarch64_reg::x1, aarch64_reg::x2, aarch64_reg::x3,
        aarch64_reg::x4, aarch64_reg::x5, aarch64_reg::x6, aarch64_reg::x7
    };
    static int next = 0;
    
    aarch64_reg reg = regs[next % 8];
    next++;
    allocated_.push_back(reg);
    return reg;
}

void aarch64_register_allocator::free(aarch64_reg reg) {
    allocated_.erase(
        std::remove(allocated_.begin(), allocated_.end(), reg),
        allocated_.end()
    );
}

void aarch64_register_allocator::spill(aarch64_reg reg) {
    stack_offset_ += 8;
}

void aarch64_register_allocator::unspill(aarch64_reg reg) {
    stack_offset_ -= 8;
}

void aarch64_register_allocator::save_callee_saved(aarch64_emitter& emitter) {
    // Push callee-saved registers
    emitter.emit_raw(0xA9BF7BFD); // STP X29, X30, [SP, #-16]!
}

void aarch64_register_allocator::restore_callee_saved(aarch64_emitter& emitter) {
    // Pop callee-saved registers
    emitter.emit_raw(0xA8C17BFD); // LDP X29, X30, [SP], #16
}

} // namespace nexuscore::jit
