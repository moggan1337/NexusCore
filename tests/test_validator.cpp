/**
 * @file test_validator.cpp
 * @brief Validator tests
 */

#include <gtest/gtest.h>
#include "nexuscore/wasm/binary_parser.hpp"

using namespace nexuscore::wasm;

TEST(ValidatorTest, ValidModule) {
    binary_parser parser;
    std::vector<uint8_t> wasm = {
        0x00, 0x61, 0x73, 0x6D,
        0x01, 0x00, 0x00, 0x00
    };
    
    auto result = parser.parse(wasm);
    ASSERT_TRUE(result.has_value());
    
    validator validator;
    EXPECT_TRUE(validator.validate(**result));
}

TEST(ValidatorTest, InvalidMagic) {
    std::vector<uint8_t> wasm = {
        0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00
    };
    
    binary_parser parser;
    auto result = parser.parse(wasm);
    EXPECT_FALSE(result.has_value());
}
