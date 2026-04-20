/**
 * @file test_jit.cpp
 * @brief JIT compiler tests
 */

#include <gtest/gtest.h>
#include "nexuscore/jit/compiler.hpp"

using namespace nexuscore::jit;

TEST(JITTest, CompilerCreation) {
    compiler_config config;
    config.target_arch = architecture::x86_64;
    
    compiler comp(config);
    EXPECT_TRUE(comp.is_enabled());
}

TEST(JITTest, CacheOperations) {
    compiler comp;
    
    // Cache should be empty initially
    auto cached = comp.get_cached(0);
    EXPECT_EQ(cached, nullptr);
    
    // Clear should work
    comp.clear_cache();
}
