#pragma once

/**
 * @file x86_64_backend.hpp
 * @brief x86-64 JIT compilation backend
 */

#include "compiler.hpp"
#include <cstdint>
#include <vector>
#include <string>
#include <functional>

namespace nexuscore::jit {

/**
 * @brief x86-64 register definitions
 */
enum class x86_64_reg : uint8_t {
    // 64-bit general purpose
    rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi,
    r8, r9, r10, r11, r12, r13, r14, r15,
    
    // 32-bit versions
    eax, ecx, edx, ebx, esp, ebp, esi, edi,
    r8d, r9d, r10d, r11d, r12d, r13d, r14d, r15d,
    
    // 16-bit versions
    ax, cx, dx, bx, sp, bp, si, di,
    r8w, r9w, r10w, r11w, r12w, r13w, r14w, r15w,
    
    // 8-bit versions
    al, cl, dl, bl, ah, ch, dh, bh,
    r8b, r9b, r10b, r11b, r12b, r13b, r14b, r15b,
    
    // SSE registers
    xmm0, xmm1, xmm2, xmm3, xmm4, xmm5, xmm6, xmm7,
    xmm8, xmm9, xmm10, xmm11, xmm12, xmm13, xmm14, xmm15,
    
    // YMM registers (AVX)
    ymm0, ymm1, ymm2, ymm3, ymm4, ymm5, ymm6, ymm7,
    ymm8, ymm9, ymm10, ymm11, ymm12, ymm13, ymm14, ymm15,
    
    // ZMM registers (AVX-512)
    zmm0, zmm1, zmm2, zmm3, zmm4, zmm5, zmm6, zmm7,
    zmm8, zmm9, zmm10, zmm11, zmm12, zmm13, zmm14, zmm15,
    zmm16, zmm17, zmm18, zmm19, zmm20, zmm21, zmm22, zmm23,
    zmm24, zmm25, zmm26, zmm27, zmm28, zmm29, zmm30, zmm31,
    
    // Segment registers
    cs, ds, es, fs, gs, ss,
    
    // Special
    rip, rflags,
    
    // No register (for memory operands)
    none
};

/**
 * @brief x86-64 instruction encoding
 */
enum class x86_64_opcode : uint16_t {
    // Arithmetic
    ADD, SUB, MUL, IMUL, DIV, IDIV,
    INC, DEC, NEG, NOT, AND, OR, XOR,
    SAL, SHL, SAR, SHR, ROL, ROR,
    
    // Compare
    CMP, TEST,
    
    // Move
    MOV, MOVZX, MOVSX, MOVSXD, LEA,
    MOVAPS, MOVAPD, MOVDQA, MOVDQU,
    MOVUPS, MOVUPD, MOVSS, MOVSD,
    
    // Stack
    PUSH, POP,
    
    // Control flow
    JMP, JE, JNE, JL, JLE, JG, JGE, JA, JAE, JB, JBE,
    JC, JNC, JO, JNO, JS, JNS, JZ, JNZ, LOOP, LOOPE, LOOPNE,
    CALL, RET, INT3,
    
    // Function prologue/epilogue
    ENTER, LEAVE,
    
    // SIMD arithmetic
    PADDB, PADDW, PADDD, PADDQ, PADDSB, PADDSW, PADDUSB, PADDUSW,
    PSUBB, PSUBW, PSUBD, PSUBQ, PSUBSB, PSUBSW, PSUBUSB, PSUBUSW,
    PMULLW, PMULLD, PMULHW, PMULHUW, PMULUDQ, PMULUDQ,
    
    // SIMD compare
    PCMPEQB, PCMPEQW, PCMPEQD, PCMPEQQ,
    PCMPGTB, PCMPGTW, PCMPGTD, PCMPGTQ,
    
    // SIMD shift
    PSLLW, PSLLD, PSLLQ, PSRLW, PSRLD, PSRLQ,
    PSRAW, PSRAD, PSRLW, PSRLD, PSRLQ,
    
    // SIMD logical
    PAND, PANDN, POR, PXOR,
    
    // SIMD conversion
    CVTPS2PD, CVTPD2PS, CVTSS2SD, CVTSD2SS,
    CVTPI2PS, CVTPI2PD, CVTTPS2PI, CVTTPD2PI,
    
    // Memory fence
    MFENCE, LFENCE, SFENCE,
    
    // CPUID for feature detection
    CPUID,
    
    // x87 FPU
    FLDCW, FNSTCW, FSTCW, FLDS, FSTS, FSTP,
    FADD, FADDP, FIADD, FSUB, FSUBP, FISUB,
    FMUL, FMULP, FIMUL, FDIV, FDIVP, FIDIV,
    FSQRT, FCOS, FSIN, FABS, FCHS,
    FCOM, FCOMP, FCOMPP, FUCOMPP, FCOMI, FCOMIP,
    FSTSW, FNSTSW, SAHF, LAHF,
    
    // Wait
    WAIT, FWAIT,
    
    // Conditional move
    CMOVNE, CMOVZ, CMOVL, CMOVLE, CMOVG, CMOVGE, CMOVA, CMOVAE,
    CMOVB, CMOVBE, CMOVC, CMOVNC, CMOVO, CMOVNO, CMOVS, CMOVNS,
    
    // Setcc
    SETE, SETNE, SETL, SETLE, SETG, SETGE, SETA, SETAE,
    SETB, SETBE, SETC, SETNC, SETO, SETNO, SETS, SETNS, SETZ,
    
    // Special
    NOP, HLT, CLC, STC, CLI, STI, CLD, STD,
    
    // BMI2
    BEXTR, BLSI, BLSMSK, BLSR,
    ANDN, BZHI, MULX, PDEP, PEXT,
    
    // LZCNT/TZCNT
    LZCNT, TZCNT, POPCNT,
    
    // BMI1
    ADD_, AND_, OR_, SUB_, XOR_, NOT_, NEG_, SHLD, SHRD,
};

/**
 * @brief x86-64 instruction operand
 */
struct x86_64_operand {
    enum class type {
        none,
        immediate,          // Immediate value
        register_,         // Register
        memory,            // [base + index * scale + displacement]
        absolute_memory,   // Absolute memory address
        label,             // Label reference
        label_offset,      // Label with offset
    } type;
    
    union {
        struct {
            int64_t value;
            int size;
        } immediate;
        
        struct {
            x86_64_reg reg;
        } reg;
        
        struct {
            x86_64_reg base;
            x86_64_reg index;
            int scale;          // 1, 2, 4, or 8
            int64_t displacement;
        } memory;
        
        struct {
            std::string name;
            int64_t offset;
        } label;
    };
    
    int size; // 1, 2, 4, 8, 16, 32, or 0 for none
    
    static x86_64_operand imm(int64_t val, int size = 8) {
        x86_64_operand op;
        op.type = type::immediate;
        op.immediate.value = val;
        op.immediate.size = size;
        op.size = size;
        return op;
    }
    
    static x86_64_operand reg(x86_64_reg r, int size = 8) {
        x86_64_operand op;
        op.type = type::register_;
        op.reg.reg = r;
        op.size = size;
        return op;
    }
    
    static x86_64_operand mem(x86_64_reg base, int64_t disp = 0, int size = 8) {
        x86_64_operand op;
        op.type = type::memory;
        op.memory.base = base;
        op.memory.index = x86_64_reg::none;
        op.memory.scale = 1;
        op.memory.displacement = disp;
        op.size = size;
        return op;
    }
    
    static x86_64_operand mem(x86_64_reg base, x86_64_reg index, int scale, 
                              int64_t disp, int size = 8) {
        x86_64_operand op;
        op.type = type::memory;
        op.memory.base = base;
        op.memory.index = index;
        op.memory.scale = scale;
        op.memory.displacement = disp;
        op.size = size;
        return op;
    }
    
    static x86_64_operand disp(x86_64_reg base, int64_t disp, int size = 8) {
        return mem(base, disp, size);
    }
    
    static x86_64_operand label(const std::string& name, int64_t offset = 0, int size = 8) {
        x86_64_operand op;
        op.type = type::label;
        op.label.name = name;
        op.label.offset = offset;
        op.size = size;
        return op;
    }
    
    static x86_64_operand none() {
        x86_64_operand op;
        op.type = type::none;
        op.size = 0;
        return op;
    }
};

/**
 * @brief x86-64 instruction
 */
struct x86_64_instruction {
    x86_64_opcode opcode;
    x86_64_operand dest;
    x86_64_operand src1;
    x86_64_operand src2;
    
    x86_64_instruction() : opcode(x86_64_opcode::NOP), 
                            dest(x86_64_operand::none()),
                            src1(x86_64_operand::none()),
                            src2(x86_64_operand::none()) {}
    
    x86_64_instruction(x86_64_opcode op, x86_64_operand d = x86_64_operand::none(),
                       x86_64_operand s1 = x86_64_operand::none(),
                       x86_64_operand s2 = x86_64_operand::none())
        : opcode(op), dest(d), src1(s1), src2(s2) {}
};

/**
 * @brief Label for branching
 */
class x86_64_label {
public:
    explicit x86_64_label(const std::string& name = "") : name_(name), id_(next_id_++) {}
    
    const std::string& name() const { return name_; }
    int id() const { return id_; }
    
    void add_patch_location(size_t position, int64_t offset);
    const std::vector<std::pair<size_t, int64_t>>& patch_locations() const {
        return patch_locations_;
    }
    
private:
    std::string name_;
    int id_;
    std::vector<std::pair<size_t, int64_t>> patch_locations_;
    static int next_id_;
};

/**
 * @brief x86-64 code emitter
 */
class x86_64_emitter {
public:
    explicit x86_64_emitter(void* buffer, size_t size);
    
    // Get current position
    size_t position() const { return pos_; }
    void* current_address() const { return static_cast<uint8_t*>(buffer_) + pos_; }
    
    // Emit bytes
    void emit_byte(uint8_t b);
    void emit_bytes(const uint8_t* data, size_t count);
    void emit_imm8(int8_t val);
    void emit_imm16(int16_t val);
    void emit_imm32(int32_t val);
    void emit_imm64(int64_t val);
    
    // Emit instructions
    void emit(x86_64_instruction inst);
    void emit_rex(int w, int r, int x, int b);
    void emit_modrm(int mod, int reg, int rm);
    void emit_sib(int scale, int index, int base);
    
    // Emit common patterns
    void emit_mov(x86_64_reg dest, x86_64_reg src, int size = 8);
    void emit_mov_imm(x86_64_reg dest, int64_t imm, int size = 8);
    void emit_mov_mem(x86_64_reg base, int64_t disp, x86_64_reg src, int size = 8);
    void emit_mov_mem(x86_64_reg dest, x86_64_reg base, int64_t disp, int size = 8);
    
    void emit_add(x86_64_reg dest, x86_64_reg src, int size = 8);
    void emit_sub(x86_64_reg dest, x86_64_reg src, int size = 8);
    void emit_imul(x86_64_reg dest, x86_64_reg src, int size = 8);
    
    void emit_cmp(x86_64_reg dest, x86_64_reg src, int size = 8);
    void emit_test(x86_64_reg dest, x86_64_reg src, int size = 8);
    
    void emit_jmp(x86_64_label& label);
    void emit_jcc(x86_64_opcode condition, x86_64_label& label);
    
    void emit_call(x86_64_reg target);
    void emit_call(void* target);
    void emit_ret();
    
    void emit_push(x86_64_reg reg);
    void emit_pop(x86_64_reg reg);
    
    void emit_prologue(int stack_size = 0);
    void emit_epilogue();
    
    // Align code
    void align(size_t alignment, uint8_t fill = 0x90);
    
    // Reserve space
    void reserve(size_t bytes);
    
    // Get code
    std::vector<uint8_t> get_code() const;
    
private:
    void* buffer_;
    size_t size_;
    size_t pos_ = 0;
    std::vector<std::pair<size_t, x86_64_label*>> pending_patches_;
};

/**
 * @brief x86-64 JIT backend
 */
class x86_64_backend {
public:
    x86_64_backend();
    ~x86_64_backend();
    
    /**
     * @brief Compile a WebAssembly function to x86-64 code
     */
    result<compiled_function_ptr> compile(const func_body& body,
                                         const func_type& type,
                                         module_ptr mod,
                                         instance_ptr inst,
                                         tier compilation_tier);
    
    /**
     * @brief Get register allocator
     */
    class register_allocator& get_allocator() { return *allocator_; }
    
    /**
     * @brief Get current emitter
     */
    x86_64_emitter* get_emitter() { return emitter_; }
    
private:
    std::unique_ptr<x86_64_emitter> emitter_;
    std::unique_ptr<register_allocator> allocator_;
    
    void* code_buffer_;
    size_t code_buffer_size_;
    
    // Compilation state
    std::vector<value> local_vars_;
    std::vector<label> control_labels_;
    std::unordered_map<size_t, x86_64_label> label_map_;
    
    // Helper methods
    void emit_prologue(const func_type& type);
    void emit_epilogue(const func_type& type);
    void emit_instruction(const instruction& inst);
    
    // Register allocation helpers
    x86_64_reg allocate_register(val_type type);
    void free_register(x86_64_reg reg);
    
    // Memory access helpers
    void emit_memory_load(x86_64_reg dest, x86_64_reg base, int64_t offset, int size);
    void emit_memory_store(x86_64_reg base, int64_t offset, x86_64_reg src, int size);
    
    // Arithmetic helpers
    void emit_i32_arith(x86_64_opcode op, const instruction& inst);
    void emit_i64_arith(x86_64_opcode op, const instruction& inst);
    void emit_f32_arith(x86_64_opcode op, const instruction& inst);
    void emit_f64_arith(x86_64_opcode op, const instruction& inst);
    
    // Control flow helpers
    void emit_branch(const instruction& inst);
    void emit_call(uint32_t func_idx);
    
    // Helper to get operand size for value type
    static int get_operand_size(val_type type);
};

/**
 * @brief Register allocator for x86-64
 */
class register_allocator {
public:
    register_allocator();
    
    // Allocate/free registers
    x86_64_reg allocate(val_type type);
    void free(x86_64_reg reg);
    
    // Spill to stack
    void spill(x86_64_reg reg);
    void unspill(x86_64_reg reg);
    
    // Save/restore caller-saved registers
    void save_caller_saved(x86_64_emitter& emitter);
    void restore_caller_saved(x86_64_emitter& emitter);
    
    // Get current stack offset
    int current_stack_offset() const { return stack_offset_; }
    
private:
    std::vector<x86_64_reg> allocated_;
    std::vector<x86_64_reg> available_;
    int stack_offset_ = 0;
    
    static constexpr x86_64_reg callee_saved[] = {
        x86_64_reg::rbx, x86_64_reg::rbp, x86_64_reg::r12, 
        x86_64_reg::r13, x86_64_reg::r14, x86_64_reg::r15
    };
    
    static constexpr x86_64_reg caller_saved[] = {
        x86_64_reg::rax, x86_64_reg::rcx, x86_64_reg::rdx,
        x86_64_reg::r8, x86_64_reg::r9, x86_64_reg::r10, x86_64_reg::r11
    };
    
    static constexpr x86_64_reg arg_regs[] = {
        x86_64_reg::rdi, x86_64_reg::rsi, x86_64_reg::rdx,
        x86_64_reg::rcx, x86_64_reg::r8, x86_64_reg::r9
    };
    
    static constexpr x86_64_reg simd_arg_regs[] = {
        x86_64_reg::xmm0, x86_64_reg::xmm1, x86_64_reg::xmm2, x86_64_reg::xmm3,
        x86_64_reg::xmm4, x86_64_reg::xmm5, x86_64_reg::xmm6, x86_64_reg::xmm7
    };
};

} // namespace nexuscore::jit
