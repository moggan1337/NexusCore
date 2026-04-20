#pragma once

/**
 * @file aarch64_backend.hpp
 * @brief ARM64/AArch64 JIT compilation backend
 */

#include "compiler.hpp"
#include <cstdint>
#include <vector>
#include <string>

namespace nexuscore::jit {

/**
 * @brief AArch64 register definitions
 */
enum class aarch64_reg : uint8_t {
    // 64-bit general purpose
    x0, x1, x2, x3, x4, x5, x6, x7,
    x8, x9, x10, x11, x12, x13, x14, x15,
    x16, x17, x18, x19, x20, x21, x22, x23,
    x24, x25, x26, x27, x28, x29, x30, sp, xzr,
    
    // 32-bit versions
    w0, w1, w2, w3, w4, w5, w6, w7,
    w8, w9, w10, w11, w12, w13, w14, w15,
    w16, w17, w18, w19, w20, w21, w22, w23,
    w24, w25, w26, w27, w28, w29, w30, wsp, wzr,
    
    // SIMD/Floating point
    v0, v1, v2, v3, v4, v5, v6, v7,
    v8, v9, v10, v11, v12, v13, v14, v15,
    v16, v17, v18, v19, v20, v21, v22, v23,
    v24, v25, v26, v27, v28, v29, v30, v31,
    
    // Aliases
    lr = x30,
    fp = x29,
    xzr64 = xzr,
    wzr32 = wzr,
    zero = xzr,
    
    // Predicate registers (SVE)
    p0, p1, p2, p3, p4, p5, p6, p7,
    p8, p9, p10, p11, p12, p13, p14, p15,
    
    none
};

/**
 * @brief AArch64 instruction opcodes
 */
enum class aarch64_opcode {
    // Arithmetic (register)
    ADD, ADDS, SUB, SUBS, MUL, MULH, MULL, MNEG, NEG, NEGS,
    AND, ANDS, ORR, EOR, BIC, BICS,ORN, EON,
    ASR, LSL, LSR, ROR, EXTR,
    ADDV, ANDV, FMAXV, FMINV, ORV, EORV,
    
    // Arithmetic (immediate)
    ADDI, ADDIS, SUBI, SUBSI, ANDI, ANDIS, ORRI, EORI,
    MOVN, MOVZ, MOVK,
    
    // Compare
    CMP, CMPS, CMN, CMNS, TST,
    
    // Move
    MOV, MVN, MOVK, MOVZ, MOVN,
    MADD, MSUB,
    
    // Load/Store
    LDR, LDRB, LDRH, LDRSB, LDRSH, LDRSW, LDRH, LDRSH, LDRSW,
    STR, STRB, STRH,
    LDUR, STUR, LDURB, LDURH,
    LDXR, STXR, LDAXR, STLXR,
    
    // Load/Store pair
    LDP, STP,
    LDPSW, STPSW,
    
    // Load/Store with immediate offset
    LDR_imm, STR_imm,
    LDRB_imm, STRB_imm,
    LDRH_imm, STRH_imm,
    LDRSB_imm, LDRSH_imm, LDRSW_imm,
    
    // Load/Store unscaled offset
    LDUR, STUR, LDURB, LDURH,
    
    // SIMD Load/Store
    LD1, LD2, LD3, LD4,
    ST1, ST2, ST3, ST4,
    
    // SIMD Load/Store with scalar
    LD1R, LD2R, LD3R, LD4R,
    
    // Branch
    B, B_cond, BL, BR, RET, CBNZ, CBZ, TBZ, TBNZ,
    BEQ, BNE, BLT, BLE, BGT, BGE,
    BCS, BCC, BMI, BPL, BVS, BVC,
    
    // Compare and branch
    CBZ, CBNZ,
    
    // Test and branch
    TBZ, TBNZ,
    
    // Call
    CALL, RET,
    
    // Exception
    SVC, BRK, HLT, DCPS1, DCPS2, DCPS3,
    
    // System
    MRS, MSR, ISB, DMB, DSB, SYS, SYSL,
    CASP, CASPA, CASPL, CASAL,
    LDAPR, LDAR, LDXR, LDAXR, STLXR, STXR,
    
    // FP arithmetic
    FADD, FSUB, FMUL, FNMUL, FDIV, FRECPE, FRECPS, FRSQRTE, FRSQRTS,
    FABS, FNEG, FSQRT, FRINTN, FRINTP, FRINTM, FRINTZ, FRINTX, FRINTA,
    FCVT, FCVTN, FCVTL, FCVTNS, FCVTNU, FCVTZU, FCVTZU,
    FCMP, FCMPE, FCCMP, FCCMPE,
    FCSEL, FCSET, FCVTMS, FCVTPS, FCVTAS, FCVTXN,
    FRECPX, FRECPE, FRSQRTE,
    
    // FP move
    FMOV, FABS, FNEG, FCVTZS, FCVTZU, SCVTF, UCVTF,
    
    // SIMD integer arithmetic
    ADD, ADDP, SUB, SUBP, MUL, MLSP, MLS, MUL,
    SADALP, UADALP, SADDLP, UADDLP, SSUBL, USUBL,
    SQADD, UQADD, SQSUB, UQSUB,
    
    // SIMD shift
    SSHLL, USHLL, SSHR, USHR, SSRA, USRA,
    SRSHR, URSHR, SRSRA, URSRA,
    
    // SIMD logical
    AND, ORR, EOR, BIC, BIF, BIT, BSN, CLS, CLZ,
    
    // SIMD comparison
    CMEQ, CMGE, CMGT, CMHI, CMHS, CMLE, CMLT,
    
    // SIMD bitwise select
    BSL, BSL1N, BSL2N, BIT, BIF,
    
    // SIMD conversion
    SCVTF, UCVTF, XTN, XTN2, SQXTN, UQXTN, SQXTUN, UQXTUN,
    
    // Crypto
    AESD, AESE, AESMC, AESIMC,
    SHA1C, SHA1H, SHA1M, SHA1P, SHA1SU0, SHA1SU1,
    SHA256H, SHA256H2, SHA256SU0, SHA256SU1,
    
    // CRC
    CRC32B, CRC32H, CRC32W, CRC32X,
    CRC32CB, CRC32CH, CRC32CW, CRC32CX,
    
    // Hint
    HINT, YIELD, WFE, WFI, SEV, SEVL,
    
    // Barriers
    DMB_ISH, DMB_ISHST, DSB_ISH, DSB_ISHST,
    ISB,
    
    // Prefetch
    PRFM, PRFUM, PLI, PLD, PLDW,
    
    // Atomics
    LDADD, LDADDAB, LDADDA, LDADDAL,
    LDCLR, LDCLRAB, LDCLRA, LDCLRAL,
    LDEOR, LDEORAB, LDEORA, LDEORAL,
    LDSET, LDSETAB, LDSETA, LDSETAL,
    LDSMAX, LDSMAXAB, LDSMAXA, LDSMAXAL,
    LDSMIN, LDSMINAB, LDSMINA, LDSMINAL,
    LDUMAX, LDUMAXAB, LDUMAXA, LDUMAXAL,
    LDUMIN, LDUMINAB, LDUMINA, LDUMINAL,
    SWP, SWPAB, SWPA, SWPAL,
    
    // Cas
    CAS, CASAB, CASA, CASAL,
    CASL, CASALH,
    
    // Conditional select
    CSEL, CSNEG, CSINC, CSINV, CSET, CSETM, CINV, CNEG,
    
    // Conditional compare
    CCMN, CCMP,
};

/**
 * @brief AArch64 condition codes
 */
enum class aarch64_condition {
    eq,  // Equal
    ne,  // Not equal
    cs, cc, // Carry set, Carry clear
    mi, pl, // Minus, Plus
    vs, vc, // Overflow set, Overflow clear
    hi, ls, // Unsigned higher, Unsigned lower or same
    ge, lt, // Signed greater or equal, Signed less than
    gt, le, // Signed greater than, Signed less or equal
    al      // Always
};

/**
 * @brief AArch64 shift types
 */
enum class aarch64_shift {
    lsl,  // Logical shift left
    lsr,  // Logical shift right
    asr,  // Arithmetic shift right
    ror   // Rotate right
};

/**
 * @brief AArch64 extend types
 */
enum class aarch64_extend {
    uxtb, // Unsigned extend byte
    uxth, // Unsigned extend halfword
    uxtw, // Unsigned extend word
    uxtx, // Unsigned extend doubleword
    sxtb, // Signed extend byte
    sxth, // Signed extend halfword
    sxtw, // Signed extend word
    sxtx  // Signed extend doubleword
};

/**
 * @brief AArch64 operand
 */
struct aarch64_operand {
    enum class type {
        none,
        immediate,
        register_,
        memory,
        memory_offset,    // [reg, #offset]
        memory_preindex,  // [reg, #offset]!
        memory_postindex // [reg], #offset
    } type;
    
    union {
        int64_t immediate;
        struct {
            aarch64_reg reg;
        } reg;
        struct {
            aarch64_reg base;
            int64_t offset;
        } memory;
        struct {
            aarch64_reg base;
            aarch64_reg offset;
            int shift; // 0, 1, 2, 3 for multiply by 1, 2, 4, 8
            aarch64_shift shift_type;
        } memory_scaled;
    };
    
    int size; // 1, 2, 4, 8, 16
    
    static aarch64_operand imm(int64_t val, int size = 8) {
        aarch64_operand op;
        op.type = type::immediate;
        op.immediate = val;
        op.size = size;
        return op;
    }
    
    static aarch64_operand reg(aarch64_reg r, int size = 8) {
        aarch64_operand op;
        op.type = type::register_;
        op.reg.reg = r;
        op.size = size;
        return op;
    }
    
    static aarch64_operand mem_offset(aarch64_reg base, int64_t offset, int size = 8) {
        aarch64_operand op;
        op.type = type::memory_offset;
        op.memory.base = base;
        op.memory.offset = offset;
        op.size = size;
        return op;
    }
    
    static aarch64_operand mem_preindex(aarch64_reg base, int64_t offset, int size = 8) {
        aarch64_operand op;
        op.type = type::memory_preindex;
        op.memory.base = base;
        op.memory.offset = offset;
        op.size = size;
        return op;
    }
    
    static aarch64_operand mem_postindex(aarch64_reg base, int64_t offset, int size = 8) {
        aarch64_operand op;
        op.type = type::memory_postindex;
        op.memory.base = base;
        op.memory.offset = offset;
        op.size = size;
        return op;
    }
    
    static aarch64_operand mem_scaled(aarch64_reg base, aarch64_reg offset, 
                                       int shift, int size = 8) {
        aarch64_operand op;
        op.type = type::memory;
        op.memory_scaled.base = base;
        op.memory_scaled.offset = offset;
        op.memory_scaled.shift = shift;
        op.size = size;
        return op;
    }
    
    static aarch64_operand none() {
        aarch64_operand op;
        op.type = type::none;
        op.size = 0;
        return op;
    }
};

/**
 * @brief AArch64 label
 */
class aarch64_label {
public:
    explicit aarch64_label(const std::string& name = "") : name_(name), id_(next_id_++) {}
    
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
 * @brief AArch64 code emitter
 */
class aarch64_emitter {
public:
    explicit aarch64_emitter(void* buffer, size_t size);
    
    size_t position() const { return pos_; }
    void* current_address() const { return static_cast<uint8_t*>(buffer_) + pos_; }
    
    // Emit instructions
    void emit_raw(uint32_t instr);
    void emit_raw_64(uint64_t instr);
    void emit_imm19(size_t target);
    void emit_imm14(int offset);
    void emit_imm26(int offset);
    
    // Register helpers
    static int reg_num(aarch64_reg r);
    static bool is_zero_reg(aarch64_reg r);
    static bool is_sp(aarch64_reg r);
    static bool is_64bit(aarch64_reg r);
    
    // Common operations
    void emit_mov(aarch64_reg dest, aarch64_reg src, int size = 8);
    void emit_mov_imm(aarch64_reg dest, int64_t imm, int size = 8);
    void emit_add(aarch64_reg dest, aarch64_reg src1, aarch64_reg src2, int size = 8);
    void emit_add_imm(aarch64_reg dest, aarch64_reg src, int64_t imm, int size = 8);
    void emit_sub(aarch64_reg dest, aarch64_reg src1, aarch64_reg src2, int size = 8);
    void emit_sub_imm(aarch64_reg dest, aarch64_reg src, int64_t imm, int size = 8);
    void emit_cmp(aarch64_reg src1, aarch64_reg src2, int size = 8);
    void emit_cmp_imm(aarch64_reg src, int64_t imm, int size = 8);
    
    void emit_load(aarch64_reg dest, aarch64_reg base, int64_t offset, int size);
    void emit_store(aarch64_reg src, aarch64_reg base, int64_t offset, int size);
    void emit_load_pair(aarch64_reg dest1, aarch64_reg dest2, aarch64_reg base, int64_t offset, int size);
    void emit_store_pair(aarch64_reg src1, aarch64_reg src2, aarch64_reg base, int64_t offset, int size);
    
    void emit_br(aarch64_reg target);
    void emit_ret();
    void emit_call(void* target);
    void emit_b(aarch64_label& label);
    void emit_b_cond(aarch64_condition cond, aarch64_label& label);
    void emit_bl(void* target);
    
    void emit_push(aarch64_reg reg1, aarch64_reg reg2 = aarch64_reg::none);
    void emit_pop(aarch64_reg reg1, aarch64_reg reg2 = aarch64_reg::none);
    
    void emit_prologue(int locals_size = 0);
    void emit_epilogue();
    
    void align(size_t alignment, uint8_t fill = 0x00);
    void emit_nop();
    void emit_trap();
    
    std::vector<uint8_t> get_code() const;
    
private:
    void* buffer_;
    size_t size_;
    size_t pos_ = 0;
    std::vector<std::pair<size_t, aarch64_label*>> pending_patches_;
};

/**
 * @brief AArch64 JIT backend
 */
class aarch64_backend {
public:
    aarch64_backend();
    ~aarch64_backend();
    
    result<compiled_function_ptr> compile(const func_body& body,
                                           const func_type& type,
                                           module_ptr mod,
                                           instance_ptr inst,
                                           tier compilation_tier);
    
    aarch64_emitter* get_emitter() { return emitter_; }
    class aarch64_register_allocator& get_allocator() { return *allocator_; }
    
private:
    std::unique_ptr<aarch64_emitter> emitter_;
    std::unique_ptr<aarch64_register_allocator> allocator_;
    
    void* code_buffer_;
    size_t code_buffer_size_;
    
    void emit_prologue(const func_type& type);
    void emit_epilogue(const func_type& type);
    void emit_instruction(const instruction& inst);
    
    static int get_operand_size(val_type type);
    
    void emit_arith_32(const instruction& inst);
    void emit_arith_64(const instruction& inst);
    void emit_float_arith(const instruction& inst);
};

/**
 * @brief AArch64 register allocator
 */
class aarch64_register_allocator {
public:
    aarch64_register_allocator();
    
    aarch64_reg allocate(val_type type);
    void free(aarch64_reg reg);
    
    void spill(aarch64_reg reg);
    void unspill(aarch64_reg reg);
    
    void save_callee_saved(aarch64_emitter& emitter);
    void restore_callee_saved(aarch64_emitter& emitter);
    
    int current_stack_offset() const { return stack_offset_; }
    
private:
    std::vector<aarch64_reg> allocated_;
    int stack_offset_;
    
    static constexpr aarch64_reg callee_saved[] = {
        aarch64_reg::x19, aarch64_reg::x20, aarch64_reg::x21, aarch64_reg::x22,
        aarch64_reg::x23, aarch64_reg::x24, aarch64_reg::x25, aarch64_reg::x26,
        aarch64_reg::x27, aarch64_reg::x28, aarch64_reg::x29, aarch64_reg::x30
    };
    
    static constexpr aarch64_reg caller_saved[] = {
        aarch64_reg::x0, aarch64_reg::x1, aarch64_reg::x2, aarch64_reg::x3,
        aarch64_reg::x4, aarch64_reg::x5, aarch64_reg::x6, aarch64_reg::x7,
        aarch64_reg::x8, aarch64_reg::x9, aarch64_reg::x10, aarch64_reg::x11,
        aarch64_reg::x12, aarch64_reg::x13, aarch64_reg::x14, aarch64_reg::x15,
        aarch64_reg::x16, aarch64_reg::x17, aarch64_reg::x18
    };
};

} // namespace nexuscore::jit
