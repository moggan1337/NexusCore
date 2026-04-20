#pragma once

/**
 * @file value.hpp
 * @brief WebAssembly value representation
 */

#include "types.hpp"
#include <bit>
#include <cstring>
#include <concepts>
#include <type_traits>

namespace nexuscore {

/**
 * @brief Represents a WebAssembly value on the stack or as a result
 * 
 * WebAssembly has four value types: i32, i64, f32, f64, and v128.
 * This class provides type-safe storage and conversion for these values.
 */
class value {
public:
    value() : type_(val_type::i32), i32_(0) {}
    
    explicit value(int32_t v) : type_(val_type::i32), i32_(v) {}
    explicit value(int64_t v) : type_(val_type::i64), i64_(v) {}
    explicit value(float v) : type_(val_type::f32), f32_(v) {}
    explicit value(double v) : type_(val_type::f64), f64_(v) {}
    explicit value(uint32_t v) : type_(val_type::i32), i32_(static_cast<int32_t>(v)) {}
    explicit value(uint64_t v) : type_(val_type::i64), i64_(static_cast<int64_t>(v)) {}
    
    explicit value(val_type t) : type_(t) {
        switch (t) {
            case val_type::i32: i32_ = 0; break;
            case val_type::i64: i64_ = 0; break;
            case val_type::f32: f32_ = 0.0f; break;
            case val_type::f64: f64_ = 0.0; break;
            default: i64_ = 0; break;
        }
    }
    
    static value i32(int32_t v) { return value(v); }
    static value i64(int64_t v) { return value(v); }
    static value f32(float v) { return value(v); }
    static value f64(double v) { return value(v); }
    static value v128(const uint8_t* v) { 
        value val; 
        val.type_ = val_type::v128;
        std::memcpy(val.v128_, v, 16);
        return val;
    }
    static value funcref(void* v) { 
        value val; 
        val.type_ = val_type::funcref;
        val.ref_ = v;
        return val;
    }
    static value externref(void* v) { 
        value val; 
        val.type_ = val_type::externref;
        val.ref_ = v;
        return val;
    }
    static value nullref() { 
        value val; 
        val.type_ = val_type::nullref;
        val.ref_ = nullptr;
        return val;
    }
    
    static value default_value(val_type type) {
        switch (type) {
            case val_type::i32: return i32(0);
            case val_type::i64: return i64(0);
            case val_type::f32: return f32(0.0f);
            case val_type::f64: return f64(0.0);
            case val_type::funcref: return funcref(nullptr);
            case val_type::externref: return externref(nullptr);
            default: return value();
        }
    }
    
    val_type type() const { return type_; }
    
    int32_t get_i32() const { 
        if (type_ == val_type::i32) return i32_;
        if (type_ == val_type::i64) return static_cast<int32_t>(i64_);
        return 0;
    }
    
    int64_t get_i64() const { 
        if (type_ == val_type::i64) return i64_;
        if (type_ == val_type::i32) return static_cast<int64_t>(i32_);
        return 0;
    }
    
    float get_f32() const { 
        if (type_ == val_type::f32) return f32_;
        if (type_ == val_type::f64) return static_cast<float>(f64_);
        return 0.0f;
    }
    
    double get_f64() const { 
        if (type_ == val_type::f64) return f64_;
        if (type_ == val_type::f32) return static_cast<double>(f32_);
        return 0.0;
    }
    
    void* get_ref() const { return ref_; }
    
    template<typename T>
    T get() const;
    
    uint64_t bits() const {
        if (type_ == val_type::i32) return static_cast<uint64_t>(i32_);
        if (type_ == val_type::i64) return static_cast<uint64_t>(i64_);
        if (type_ == val_type::f32) return std::bit_cast<uint32_t>(f32_);
        if (type_ == val_type::f64) return std::bit_cast<uint64_t>(f64_);
        return 0;
    }
    
    void set_i32(int32_t v) { type_ = val_type::i32; i32_ = v; }
    void set_i64(int64_t v) { type_ = val_type::i64; i64_ = v; }
    void set_f32(float v) { type_ = val_type::f32; f32_ = v; }
    void set_f64(double v) { type_ = val_type::f64; f64_ = v; }
    void set_ref(void* v) { ref_ = v; }
    
    bool is_zero() const {
        switch (type_) {
            case val_type::i32: return i32_ == 0;
            case val_type::i64: return i64_ == 0;
            case val_type::f32: return f32_ == 0.0f;
            case val_type::f64: return f64_ == 0.0;
            case val_type::funcref:
            case val_type::externref:
            case val_type::nullref:
                return ref_ == nullptr;
            default: return true;
        }
    }
    
    bool operator==(const value& other) const {
        if (type_ != other.type_) return false;
        switch (type_) {
            case val_type::i32: return i32_ == other.i32_;
            case val_type::i64: return i64_ == other.i64_;
            case val_type::f32: return f32_ == other.f32_;
            case val_type::f64: return f64_ == other.f64_;
            case val_type::v128: return std::memcmp(v128_, other.v128_, 16) == 0;
            case val_type::funcref:
            case val_type::externref:
            case val_type::anyref:
            case val_type::nullref:
                return ref_ == other.ref_;
            default: return true;
        }
    }
    
private:
    val_type type_;
    union {
        int32_t i32_;
        int64_t i64_;
        float f32_;
        double f64_;
        uint8_t v128_[16];
        void* ref_;
    };
};

// Template specializations
template<>
inline int32_t value::get<int32_t>() const { return get_i32(); }

template<>
inline int64_t value::get<int64_t>() const { return get_i64(); }

template<>
inline float value::get<float>() const { return get_f32(); }

template<>
inline double value::get<double>() const { return get_f64(); }

template<>
inline uint32_t value::get<uint32_t>() const { return static_cast<uint32_t>(get_i32()); }

template<>
inline uint64_t value::get<uint64_t>() const { return static_cast<uint64_t>(get_i64()); }

template<>
inline void* value::get<void*>() const { return get_ref(); }

template<>
inline bool value::get<bool>() const { return !is_zero(); }

/**
 * @brief Stack of values for function calls
 */
class value_stack {
public:
    value_stack() : stack_(1024) {}
    
    void push(const value& v) {
        if (stack_.size() >= stack_.capacity()) {
            stack_.reserve(stack_.capacity() * 2);
        }
        stack_.push_back(v);
    }
    
    value pop() {
        if (stack_.empty()) {
            throw std::runtime_error("Stack underflow");
        }
        auto v = stack_.back();
        stack_.pop_back();
        return v;
    }
    
    value& top() {
        return stack_.back();
    }
    
    const value& top() const {
        return stack_.back();
    }
    
    value& get(size_t index) {
        return stack_[stack_.size() - 1 - index];
    }
    
    const value& get(size_t index) const {
        return stack_[stack_.size() - 1 - index];
    }
    
    size_t size() const { return stack_.size(); }
    bool empty() const { return stack_.empty(); }
    void clear() { stack_.clear(); }
    
    void drop(size_t count = 1) {
        for (size_t i = 0; i < count && !stack_.empty(); ++i) {
            stack_.pop_back();
        }
    }
    
    template<typename T>
    T pop_as() {
        auto v = pop();
        return v.get<T>();
    }
    
    template<typename T>
    void push_as(T v) {
        push(value::default_value(val_type::i32));
        top() = value(v);
    }
    
    std::span<const value> span() const {
        return std::span(stack_);
    }
    
    std::span<value> span() {
        return std::span(stack_);
    }
    
private:
    std::vector<value> stack_;
};

/**
 * @brief Result type for operations that can return multiple values
 */
class result {
public:
    result() : has_value_(false) {}
    explicit result(std::vector<value> vals) : values_(std::move(vals)), has_value_(true) {}
    
    bool has_value() const { return has_value_; }
    const std::vector<value>& values() const { return values_; }
    std::vector<value>& values() { return values_; }
    
    value& operator[](size_t i) { return values_[i]; }
    const value& operator[](size_t i) const { return values_[i]; }
    
    size_t size() const { return values_.size(); }
    
    template<typename T>
    T get_single() const {
        if (values_.empty()) return T{};
        return values_[0].get<T>();
    }
    
private:
    std::vector<value> values_;
    bool has_value_;
};

} // namespace nexuscore
