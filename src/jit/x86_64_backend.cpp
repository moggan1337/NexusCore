/**
 * @file x86_64_backend.cpp
 * @brief x86-64 JIT backend implementation
 */

#include "nexuscore/jit/x86_64_backend.hpp"
#include "nexuscore/utils/logger.hpp"
#include <sys/mman.h>
#include <cstring>

namespace nexuscore::jit {

// ============================================================================
// x86_64 emitter implementation
// ============================================================================

x86_64_emitter::x86_64_emitter(void* buffer, size_t size)
    : buffer_(buffer), size_(size) {}

void x86_64_emitter::emit_byte(uint8_t b) {
    if (pos_ < size_) {
        static_cast<uint8_t*>(buffer_)[pos_++] = b;
    }
}

void x86_64_emitter::emit_bytes(const uint8_t* data, size_t count) {
    if (pos_ + count <= size_) {
        std::memcpy(static_cast<uint8_t*>(buffer_) + pos_, data, count);
        pos_ += count;
    }
}

void x86_64_emitter::emit_imm8(int8_t val) {
    emit_byte(static_cast<uint8_t>(val));
}

void x86_64_emitter::emit_imm16(int16_t val) {
    emit_bytes(reinterpret_cast<const uint8_t*>(&val), 2);
}

void x86_64_emitter::emit_imm32(int32_t val) {
    emit_bytes(reinterpret_cast<const uint8_t*>(&val), 4);
}

void x86_64_emitter::emit_imm64(int64_t val) {
    emit_bytes(reinterpret_cast<const uint8_t*>(&val), 8);
}

void x86_64_emitter::emit(x86_64_instruction inst) {
    // Simplified instruction emission
    // Full implementation would handle all x86_64 encoding cases
    
    switch (inst.opcode) {
        case x86_64_opcode::MOV:
            // REX.W + 89 /r: ModRM:r/m <- Reg
            emit_byte(0x48); // REX.W
            emit_byte(0x89);
            // Emit ModRM
            if (inst.dest.type == x86_64_operand::type::register_ &&
                inst.src1.type == x86_64_operand::type::register_) {
                int modrm = 0xC0; // 11
                modrm |= (static_cast<int>(inst.dest.reg.reg) & 7) << 3;
                modrm |= (static_cast<int>(inst.src1.reg.reg) & 7);
                emit_byte(static_cast<uint8_t>(modrm));
            }
            break;
            
        case x86_64_opcode::RET:
            emit_byte(0xC3);
            break;
            
        case x86_64_opcode::NOP:
            emit_byte(0x90);
            break;
            
        case x86_64_opcode::PUSH:
            emit_byte(0x50 + static_cast<int>(inst.dest.reg.reg) % 8);
            break;
            
        case x86_64_opcode::POP:
            emit_byte(0x58 + static_cast<int>(inst.dest.reg.reg) % 8);
            break;
            
        case x86_64_opcode::ADD:
            emit_byte(0x48); // REX.W
            emit_byte(0x01);
            // ModRM would be added here
            break;
            
        case x86_64_opcode::SUB:
            emit_byte(0x48); // REX.W
            emit_byte(0x29);
            break;
            
        default:
            LOG_WARN("Unimplemented x86_64 opcode: " + 
                    std::to_string(static_cast<int>(inst.opcode)));
            break;
    }
}

void x86_64_emitter::emit_mov(x86_64_reg dest, x86_64_reg src, int size) {
    uint8_t rex = 0x48; // REX.W
    if (size == 4) rex = 0x40;
    emit_byte(rex);
    emit_byte(0x89);
    
    int modrm = 0xC0;
    modrm |= (static_cast<int>(dest) & 7) << 3;
    modrm |= (static_cast<int>(src) & 7);
    emit_byte(static_cast<uint8_t>(modrm));
}

void x86_64_emitter::emit_mov_imm(x86_64_reg dest, int64_t imm, int size) {
    if (size == 8) {
        emit_byte(0x48); // REX.W
        emit_byte(0xB8 + (static_cast<int>(dest) & 7));
        emit_imm64(imm);
    } else if (size == 4) {
        emit_byte(0x41); // REX.B
        emit_byte(0xB8 + (static_cast<int>(dest) & 7));
        emit_imm32(static_cast<int32_t>(imm));
    }
}

void x86_64_emitter::emit_call(void* target) {
    emit_byte(0xE8);
    int32_t offset = static_cast<int32_t>(
        reinterpret_cast<uint8_t*>(target) - (static_cast<uint8_t*>(buffer_) + pos_ + 4)
    );
    emit_imm32(offset);
}

void x86_64_emitter::emit_ret() {
    emit_byte(0xC3);
}

void x86_64_emitter::emit_prologue(int stack_size) {
    // Push rbp
    emit_byte(0x55);
    
    // mov rbp, rsp
    emit_byte(0x48);
    emit_byte(0x89);
    emit_byte(0xE5);
    
    // Subtract for local variables
    if (stack_size > 0) {
        emit_byte(0x48);
        emit_byte(0x81);
        emit_byte(0xEC);
        emit_imm32(stack_size);
    }
}

void x86_64_emitter::emit_epilogue() {
    // mov rsp, rbp
    emit_byte(0x48);
    emit_byte(0x89);
    emit_byte(0xEC);
    
    // pop rbp
    emit_byte(0x5D);
}

void x86_64_emitter::align(size_t alignment, uint8_t fill) {
    size_t mod = pos_ % alignment;
    if (mod != 0) {
        size_t padding = alignment - mod;
        for (size_t i = 0; i < padding; ++i) {
            emit_byte(fill);
        }
    }
}

void x86_64_emitter::reserve(size_t bytes) {
    pos_ += bytes;
}

std::vector<uint8_t> x86_64_emitter::get_code() const {
    return std::vector<uint8_t>(
        static_cast<const uint8_t*>(buffer_),
        static_cast<const uint8_t*>(buffer_) + pos_
    );
}

// ============================================================================
// x86_64 backend implementation
// ============================================================================

x86_64_backend::x86_64_backend() {
    // Allocate code buffer
    constexpr size_t code_buffer_size = 64 * 1024; // 64KB
    code_buffer_ = mmap(nullptr, code_buffer_size,
                        PROT_READ | PROT_WRITE | PROT_EXEC,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    code_buffer_size_ = code_buffer_;
    
    emitter_ = std::make_unique<x86_64_emitter>(code_buffer_, code_buffer_size);
    allocator_ = std::make_unique<register_allocator>();
}

x86_64_backend::~x86_64_backend() {
    if (code_buffer_) {
        munmap(code_buffer_, 64 * 1024);
    }
}

result<compiled_function_ptr> x86_64_backend::compile(const func_body& body,
                                                       const func_type& type,
                                                       module_ptr mod,
                                                       instance_ptr inst,
                                                       tier compilation_tier) {
    auto compiled = std::make_shared<compiled_function>();
    compiled->compilation_tier = compilation_tier;
    
    // Emit function prologue
    emit_prologue(type);
    
    // Calculate stack space needed for locals
    int locals_size = 0;
    for (auto vt : body.local_types) {
        locals_size += val_type_size(vt);
    }
    
    // Reserve space for locals if needed
    if (locals_size > 0) {
        emitter_->emit_byte(0x48); // REX.W
        emitter_->emit_byte(0x81);
        emitter_->emit_byte(0xEC);
        emitter_->emit_imm32(locals_size);
    }
    
    // Emit each instruction
    for (const auto& inst : body.body.instructions) {
        emit_instruction(inst);
    }
    
    // Emit epilogue
    emit_epilogue();
    
    compiled->code_ptr = emitter_->current_address();
    compiled->code_size = emitter_->position();
    
    // Make code executable
    mprotect(code_buffer_, 64 * 1024, PROT_READ | PROT_EXEC);
    
    LOG_DEBUG("Compiled function: " + std::to_string(compiled->code_size) + " bytes");
    
    return compiled;
}

void x86_64_backend::emit_prologue(const func_type& type) {
    // Standard x86_64 prologue
    emitter_->emit_byte(0x55); // push rbp
    emitter_->emit_byte(0x48);
    emitter_->emit_byte(0x89);
    emitter_->emit_byte(0xE5); // mov rbp, rsp
    
    // Save callee-saved registers
    emitter_->emit_byte(0x53); // push rbx
    emitter_->emit_byte(0x56); // push rsi
    emitter_->emit_byte(0x57); // push rdi
    emitter_->emit_byte(0x41);
    emitter_->emit_byte(0x54); // push r12
    emitter_->emit_byte(0x41);
    emitter_->emit_byte(0x55); // push r13
    emitter_->emit_byte(0x41);
    emitter_->emit_byte(0x56); // push r14
    emitter_->emit_byte(0x41);
    emitter_->emit_byte(0x57); // push r15
}

void x86_64_backend::emit_epilogue(const func_type&) {
    // Restore callee-saved registers
    emitter_->emit_byte(0x41);
    emitter_->emit_byte(0x5F); // pop r15
    emitter_->emit_byte(0x41);
    emitter_->emit_byte(0x5E); // pop r14
    emitter_->emit_byte(0x41);
    emitter_->emit_byte(0x5D); // pop r13
    emitter_->emit_byte(0x41);
    emitter_->emit_byte(0x5C); // pop r12
    emitter_->emit_byte(0x5F); // pop rdi
    emitter_->emit_byte(0x5E); // pop rsi
    emitter_->emit_byte(0x5B); // pop rbx
    
    // Leave
    emitter_->emit_byte(0xC9);
    
    // Return
    emitter_->emit_byte(0xC3);
}

void x86_64_backend::emit_instruction(const instruction& inst) {
    switch (inst.op) {
        case opcode::unreachable:
            // ud2 - undefined instruction (traps)
            emitter_->emit_byte(0x0F);
            emitter_->emit_byte(0x0B);
            break;
            
        case opcode::nop:
            emitter_->emit_byte(0x90);
            break;
            
        case opcode::i32_const: {
            int32_t val = inst.get_immediate<int32_t>();
            emitter_->emit_byte(0xB8); // mov eax, imm32
            emitter_->emit_imm32(val);
            emitter_->emit_byte(0x50); // push rax
            break;
        }
        
        case opcode::i64_const: {
            int64_t val = inst.get_immediate<int64_t>();
            emitter_->emit_byte(0x48);
            emitter_->emit_byte(0xB8); // mov rax, imm64
            emitter_->emit_imm64(val);
            emitter_->emit_byte(0x50); // push rax
            break;
        }
        
        case opcode::i32_add: {
            // pop rax
            emitter_->emit_byte(0x58);
            // add [rsp], eax
            emitter_->emit_byte(0x01);
            emitter_->emit_byte(0x04);
            emitter_->emit_byte(0x24);
            break;
        }
        
        case opcode::i32_sub: {
            // pop rax
            emitter_->emit_byte(0x58);
            // sub [rsp], eax
            emitter_->emit_byte(0x29);
            emitter_->emit_byte(0x04);
            emitter_->emit_byte(0x24);
            break;
        }
        
        case opcode::i32_mul: {
            // pop rax
            emitter_->emit_byte(0x58);
            // imul dword ptr [rsp], eax
            emitter_->emit_byte(0x0F);
            emitter_->emit_byte(0xAF);
            emitter_->emit_byte(0x04);
            emitter_->emit_byte(0x24);
            break;
        }
        
        case opcode::drop: {
            // add rsp, 8
            emitter_->emit_byte(0x48);
            emitter_->emit_byte(0x83);
            emitter_->emit_byte(0xC4);
            emitter_->emit_byte(0x08);
            break;
        }
        
        case opcode::end: {
            // Check if this is function end - emit epilogue
            // This is simplified
            break;
        }
        
        default:
            LOG_DEBUG("Unimplemented instruction in x86_64 backend");
            break;
    }
}

int x86_64_backend::get_operand_size(val_type type) {
    switch (type) {
        case val_type::i32:
        case val_type::f32:
        case val_type::funcref:
        case val_type::externref:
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
// Register allocator implementation
// ============================================================================

register_allocator::register_allocator() {
    // Initialize available registers
    // General purpose: rax, rcx, rdx, rsi, rdi, r8-r11
    available_ = {
        x86_64_reg::rax, x86_64_reg::rcx, x86_64_reg::rdx,
        x86_64_reg::rsi, x86_64_reg::rdi,
        x86_64_reg::r8, x86_64_reg::r9, x86_64_reg::r10, x86_64_reg::r11
    };
}

x86_64_reg register_allocator::allocate(val_type type) {
    if (available_.empty()) {
        spill(x86_64_reg::rax);
    }
    
    x86_64_reg reg = available_.back();
    available_.pop_back();
    allocated_.push_back(reg);
    return reg;
}

void register_allocator::free(x86_64_reg reg) {
    allocated_.erase(
        std::remove(allocated_.begin(), allocated_.end(), reg),
        allocated_.end()
    );
    available_.push_back(reg);
}

void register_allocator::spill(x86_64_reg reg) {
    stack_offset_ += 8;
    // Would emit code to store register to stack
}

void register_allocator::unspill(x86_64_reg reg) {
    stack_offset_ -= 8;
    // Would emit code to load register from stack
}

void register_allocator::save_caller_saved(x86_64_emitter& emitter) {
    // Push caller-saved registers
    emitter.emit_byte(0x51); // push rcx
    emitter.emit_byte(0x52); // push rdx
    emitter.emit_byte(0x41);
    emitter.emit_byte(0x50); // push r8
    emitter.emit_byte(0x41);
    emitter.emit_byte(0x51); // push r9
    emitter.emit_byte(0x41);
    emitter.emit_byte(0x52); // push r10
    emitter.emit_byte(0x41);
    emitter.emit_byte(0x53); // push r11
}

void register_allocator::restore_caller_saved(x86_64_emitter& emitter) {
    // Pop caller-saved registers (in reverse order)
    emitter.emit_byte(0x41);
    emitter.emit_byte(0x5B); // pop r11
    emitter.emit_byte(0x41);
    emitter.emit_byte(0x5A); // pop r10
    emitter.emit_byte(0x41);
    emitter.emit_byte(0x59); // pop r9
    emitter.emit_byte(0x41);
    emitter.emit_byte(0x58); // pop r8
    emitter.emit_byte(0x5A); // pop rdx
    emitter.emit_byte(0x59); // pop rcx
}

} // namespace nexuscore::jit
