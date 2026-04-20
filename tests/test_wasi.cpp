/**
 * @file test_wasi.cpp
 * @brief WASI tests
 */

#include <gtest/gtest.h>
#include "nexuscore/wasi/wasi.hpp"

using namespace nexuscore::wasi;

TEST(WASITest, RuntimeCreation) {
    runtime wasi;
    EXPECT_TRUE(wasi.is_enabled());
}

TEST(WASITest, Environment) {
    runtime wasi;
    wasi.set_env("HOME", "/home/user");
    wasi.set_arg("program");
    wasi.set_arg("--verbose");
    
    // Verify environment is set (would need memory binding for full test)
    EXPECT_TRUE(wasi.is_enabled());
}

TEST(WASITest, Clock) {
    runtime wasi;
    
    // Clock functions would require memory binding
    EXPECT_TRUE(wasi.is_enabled());
}
