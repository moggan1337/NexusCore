/**
 * @file test_executor.cpp
 * @brief Executor tests
 */

#include <gtest/gtest.h>
#include "nexuscore/executor.hpp"
#include "nexuscore/instance.hpp"

using namespace nexuscore;

TEST(ExecutorTest, SimpleFunction) {
    // This is a placeholder test
    // Full tests would require compiled WASM modules
    EXPECT_TRUE(true);
}

TEST(ExecutorTest, StackOperations) {
    executor exec(nullptr, nullptr);
    
    exec.push_value(value::i32(42));
    EXPECT_EQ(exec.stack_height(), 1);
    
    auto val = exec.pop_value();
    EXPECT_EQ(val.get_i32(), 42);
    EXPECT_EQ(exec.stack_height(), 0);
}
