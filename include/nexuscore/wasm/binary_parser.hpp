#pragma once

/**
 * @file binary_parser.hpp
 * @brief WebAssembly binary parser
 */

#include "nexuscore/module.hpp"
#include "nexuscore/types.hpp"
#include <vector>
#include <string>
#include <cstdint>
#include <unordered_map>

namespace nexuscore::wasm {

/**
 * @brief Binary parser for WebAssembly modules
 */
class binary_parser {
public:
    binary_parser();
    
    /**
     * @brief Parse a WASM binary
     * @param wasm_binary Raw WASM binary data
     * @return Parsed module or error
     */
    result<module_ptr> parse(const std::vector<uint8_t>& wasm_binary);
    
    /**
     * @brief Get parsing error message
     */
    const std::string& error_message() const { return error_message_; }
    
    /**
     * @brief Reset parser state
     */
    void reset();
    
private:
    // Section IDs
    enum class section_id : uint8_t {
        custom = 0,
        type = 1,
        import = 2,
        function = 3,
        table = 4,
        memory = 5,
        global = 6,
        export_ = 7,
        start = 8,
        elem = 9,
        code = 10,
        data = 11,
        data_count = 12,
    };
    
    std::vector<uint8_t> buffer_;
    size_t pos_ = 0;
    module_ptr module_;
    std::string error_message_;
    
    // Parsing helpers
    bool parse_magic_version();
    bool parse_custom_section();
    bool parse_type_section();
    bool parse_import_section();
    bool parse_function_section();
    bool parse_table_section();
    bool parse_memory_section();
    bool parse_global_section();
    bool parse_export_section();
    bool parse_start_section();
    bool parse_elem_section();
    bool parse_code_section();
    bool parse_data_section();
    bool parse_data_count_section();
    
    void parse_name_section(size_t end);
    void parse_name_map(std::unordered_map<uint32_t, std::string>& map);
    
    expression parse_expression();
    instruction parse_instruction(uint8_t first_byte);
    
    // Value reading
    uint8_t read_u8();
    uint16_t read_u16();
    uint32_t read_u32();
    uint64_t read_u64();
    int8_t read_s8();
    int16_t read_s16();
    int32_t read_i32();
    int64_t read_i64();
    val_type read_val_type();
    limits read_limits();
    
    std::vector<uint8_t> read_bytes(size_t count);
    std::string read_string(size_t len);
    
    void skip_section();
    void update_import_counts();
    
    size_t remaining() const { return buffer_.size() - pos_; }
};

/**
 * @brief WebAssembly validator
 * 
 * Validates WebAssembly modules according to the specification.
 */
class validator {
public:
    validator();
    
    /**
     * @brief Validate a module
     * @param mod Module to validate
     * @return true if valid
     */
    bool validate(const module& mod);
    
    /**
     * @brief Get validation error message
     */
    const std::string& error_message() const { return error_message_; }
    
    /**
     * @brief Get validation error offset
     */
    size_t error_offset() const { return error_offset_; }
    
private:
    std::string error_message_;
    size_t error_offset_ = 0;
    const module* module_ = nullptr;
    
    // Validation functions
    bool validate_types();
    bool validate_imports();
    bool validate_functions();
    bool validate_tables();
    bool validate_memories();
    bool validate_globals();
    bool validate_exports();
    bool validate_elements();
    bool validate_code();
    bool validate_data();
    
    bool validate_func_type(const func_type& ft);
    bool validate_limits(const limits& lim);
    
    bool validate_expression(const expression& expr, 
                            std::vector<val_type> expected_types,
                            std::vector<val_type>& result_types,
                            bool mutable_globals = false);
    
    bool validate_instruction(const instruction& inst,
                            std::vector<val_type>& stack,
                            std::vector<block_type>& control_stack,
                            bool in_structural = false);
    
    void set_error(const std::string& msg, size_t offset = 0);
    
    // Type checking helpers
    bool check_type(val_type expected, val_type actual);
    bool check_types_match(const std::vector<val_type>& expected,
                          const std::vector<val_type>& actual);
};

} // namespace nexuscore::wasm
