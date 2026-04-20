#pragma once

/**
 * @file func_type.hpp
 * @brief WebAssembly function type utilities
 */

#include "types.hpp"
#include <vector>
#include <string>
#include <sstream>

namespace nexuscore {

/**
 * @brief Hash function for func_type
 */
struct func_type_hash {
    size_t operator()(const func_type& ft) const {
        size_t h = ft.params.size();
        for (const auto& p : ft.params) {
            h = h * 31 + static_cast<size_t>(p);
        }
        h = h * 31 + ft.results.size();
        for (const auto& r : ft.results) {
            h = h * 31 + static_cast<size_t>(r);
        }
        return h;
    }
};

/**
 * @brief Equality comparison for func_type
 */
inline bool operator==(const func_type& a, const func_type& b) {
    return a.params == b.params && a.results == b.results;
}

/**
 * @brief Inequality comparison for func_type
 */
inline bool operator!=(const func_type& a, const func_type& b) {
    return !(a == b);
}

/**
 * @brief Convert func_type to string representation
 */
inline std::string func_type_to_string(const func_type& ft) {
    std::ostringstream oss;
    oss << "(";
    for (size_t i = 0; i < ft.params.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << val_type_name(ft.params[i]);
    }
    oss << ") -> (";
    for (size_t i = 0; i < ft.results.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << val_type_name(ft.results[i]);
    }
    oss << ")";
    return oss.str();
}

/**
 * @brief Parse func_type from string representation
 */
inline std::optional<func_type> parse_func_type(const std::string& str) {
    // Simple parser for format: "(i32, f64) -> (f32)"
    func_type ft;
    size_t pos = str.find("->");
    if (pos == std::string::npos) return std::nullopt;
    
    // Parse params (simplified)
    std::string params_str = str.substr(1, pos - 1);
    std::string results_str = str.substr(pos + 2);
    
    // Trim whitespace and parentheses
    auto trim = [](std::string s) {
        size_t start = s.find_first_not_of(" \t\n\r");
        size_t end = s.find_last_not_of(" \t\n\r");
        if (start == std::string::npos) return std::string();
        return s.substr(start, end - start + 1);
    };
    
    params_str = trim(params_str);
    results_str = trim(results_str);
    
    if (!params_str.empty() && params_str != "void") {
        std::istringstream iss(params_str);
        std::string token;
        while (std::getline(iss, token, ',')) {
            token = trim(token);
            if (token == "i32") ft.params.push_back(val_type::i32);
            else if (token == "i64") ft.params.push_back(val_type::i64);
            else if (token == "f32") ft.params.push_back(val_type::f32);
            else if (token == "f64") ft.params.push_back(val_type::f64);
            else return std::nullopt;
        }
    }
    
    if (!results_str.empty() && results_str != "void") {
        results_str = results_str.substr(0, results_str.find(')'));
        std::istringstream iss(results_str);
        std::string token;
        while (std::getline(iss, token, ',')) {
            token = trim(token);
            if (token == "i32") ft.results.push_back(val_type::i32);
            else if (token == "i64") ft.results.push_back(val_type::i64);
            else if (token == "f32") ft.results.push_back(val_type::f32);
            else if (token == "f64") ft.results.push_back(val_type::f64);
            else return std::nullopt;
        }
    }
    
    return ft;
}

/**
 * @brief Check if func_type matches for indirect call
 */
inline bool func_types_match(const func_type& expected, const func_type& actual) {
    return expected == actual;
}

/**
 * @brief Get result arity of a func_type
 */
inline uint32_t func_type_arity(const func_type& ft) {
    return static_cast<uint32_t>(ft.results.size());
}

/**
 * @brief Get parameter arity of a func_type
 */
inline uint32_t func_type_param_arity(const func_type& ft) {
    return static_cast<uint32_t>(ft.params.size());
}

/**
 * @brief Validate value types match function signature
 */
inline bool validate_value_types(const std::vector<value>& values, 
                                  const std::vector<val_type>& expected_types) {
    if (values.size() != expected_types.size()) return false;
    for (size_t i = 0; i < values.size(); ++i) {
        if (values[i].type() != expected_types[i]) return false;
    }
    return true;
}

/**
 * @brief Create a void->void function type
 */
inline func_type make_void_void_type() {
    return func_type{{}, {}};
}

/**
 * @brief Create a function type with single i32 parameter and result
 */
inline func_type make_i32_i32_type() {
    return func_type{{val_type::i32}, {val_type::i32}};
}

/**
 * @brief Create a function type with two i32 parameters and i32 result
 */
inline func_type make_ii_i_type() {
    return func_type{{val_type::i32, val_type::i32}, {val_type::i32}};
}

/**
 * @brief Create a function type for memory allocation (i32 -> i32)
 */
inline func_type make_alloc_type() {
    return func_type{{val_type::i32}, {val_type::i32}};
}

/**
 * @brief Create a function type for memory deallocation (i32 ->)
 */
inline func_type make_dealloc_type() {
    return func_type{{val_type::i32}, {}};
}

} // namespace nexuscore
