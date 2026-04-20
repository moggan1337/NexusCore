/**
 * @file test_parser.cpp
 * @brief Parser tests
 */

#include <gtest/gtest.h>
#include "nexuscore/wasm/binary_parser.hpp"

using namespace nexuscore::wasm;

TEST(ParserTest, EmptyModule) {
    // Minimal valid WASM module
    std::vector<uint8_t> wasm = {
        0x00, 0x61, 0x73, 0x6D, // magic
        0x01, 0x00, 0x00, 0x00  // version
    };
    
    binary_parser parser;
    auto result = parser.parse(wasm);
    
    EXPECT_TRUE(result.has_value());
    EXPECT_EQ((*result)->version, 1);
}

TEST(ParserTest, TypeSection) {
    // Module with type section
    std::vector<uint8_t> wasm = {
        0x00, 0x61, 0x73, 0x6D, // magic
        0x01, 0x00, 0x00, 0x00, // version
        0x01, // type section
        0x07, // section size
        0x01, // type count
        0x60, // func type
        0x02, // param count
        0x7F, 0x7F, // i32, i32
        0x01, // result count
        0x7E  // i64
    };
    
    binary_parser parser;
    auto result = parser.parse(wasm);
    
    EXPECT_TRUE(result.has_value());
    EXPECT_EQ((*result)->types.size(), 1);
    EXPECT_EQ((*result)->types[0].params.size(), 2);
    EXPECT_EQ((*result)->types[0].results.size(), 1);
}
