/**
 * @file test_memory.cpp
 * @brief Memory tests
 */

#include <gtest/gtest.h>
#include "nexuscore/memory/linear_memory.hpp"

using namespace nexuscore::memory;

TEST(MemoryTest, Creation) {
    linear_memory mem(1, 10); // 1 initial page, 10 max
    EXPECT_EQ(mem.pages(), 1);
    EXPECT_EQ(mem.max_pages(), 10);
}

TEST(MemoryTest, Growth) {
    linear_memory mem(1, 10);
    EXPECT_EQ(mem.pages(), 1);
    
    int32_t old_pages = mem.grow(1);
    EXPECT_EQ(old_pages, 1);
    EXPECT_EQ(mem.pages(), 2);
}

TEST(MemoryTest, BoundsChecking) {
    linear_memory mem(1); // 1 page = 64KB
    
    // Valid access
    EXPECT_TRUE(mem.bounds_check(0, 4));
    
    // Out of bounds
    EXPECT_FALSE(mem.bounds_check(65536, 4));
}

TEST(MemoryTest, ReadWrite) {
    linear_memory mem(1);
    
    mem.set_byte(0, 0x42);
    EXPECT_EQ(mem.get_byte(0), 0x42);
    
    mem.write<uint32_t>(4, 0x12345678);
    auto val = mem.read<uint32_t>(4);
    EXPECT_EQ(val, 0x12345678);
}
