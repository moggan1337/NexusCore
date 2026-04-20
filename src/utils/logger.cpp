/**
 * @file logger.cpp
 * @brief Logger implementation
 */

#include "nexuscore/utils/logger.hpp"
#include <iostream>
#include <cstdarg>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace nexuscore::utils {

// ============================================================================
// Logger implementations
// ============================================================================

stream_logger::stream_logger(FILE* stream, log_level min_level)
    : stream_(stream), min_level_(min_level) {}

void stream_logger::log(log_level level, const std::string& message) {
    if (level < min_level_) return;
    
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    
    std::ostringstream oss;
    oss << "[" << std::put_time(std::localtime(&time), "%H:%M:%S")
        << "." << std::setfill('0') << std::setw(3) << ms.count() << "] "
        << "[" << log_level_name(level) << "] " << message << "\n";
    
    std::fputs(oss.str().c_str(), stream_);
}

void stream_logger::logf(log_level level, const char* format, ...) {
    if (level < min_level_) return;
    
    va_list args;
    va_start(args, format);
    char buffer[4096];
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    
    log(level, buffer);
}

callback_logger::callback_logger(callback_type callback) : callback_(std::move(callback)) {}

void callback_logger::log(log_level level, const std::string& message) {
    callback_(level, message);
}

void callback_logger::logf(log_level level, const char* format, ...) {
    va_list args;
    va_start(args, format);
    char buffer[4096];
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    
    callback_(level, buffer);
}

// ============================================================================
// Global logger
// ============================================================================

global_logger& global_logger::instance() {
    static global_logger instance;
    return instance;
}

global_logger::global_logger() {
    logger_ = std::make_unique<stream_logger>(stdout, log_level::info);
}

void global_logger::set_logger(std::unique_ptr<logger> logger) {
    logger_ = std::move(logger);
}

void global_logger::log_impl(log_level level, const std::string& msg) {
    if (logger_) {
        logger_->log(level, msg);
    }
}

void global_logger::trace(const std::string& msg) {
    log_impl(log_level::trace, msg);
}

void global_logger::debug(const std::string& msg) {
    log_impl(log_level::debug, msg);
}

void global_logger::info(const std::string& msg) {
    log_impl(log_level::info, msg);
}

void global_logger::warn(const std::string& msg) {
    log_impl(log_level::warn, msg);
}

void global_logger::error(const std::string& msg) {
    log_impl(log_level::error, msg);
}

void global_logger::fatal(const std::string& msg) {
    log_impl(log_level::fatal, msg);
}

void global_logger::tracef(const char* format, ...) {
    if (log_level::trace < min_level_) return;
    va_list args;
    va_start(args, format);
    char buffer[4096];
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    log_impl(log_level::trace, buffer);
}

void global_logger::debugf(const char* format, ...) {
    if (log_level::debug < min_level_) return;
    va_list args;
    va_start(args, format);
    char buffer[4096];
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    log_impl(log_level::debug, buffer);
}

void global_logger::infof(const char* format, ...) {
    if (log_level::info < min_level_) return;
    va_list args;
    va_start(args, format);
    char buffer[4096];
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    log_impl(log_level::info, buffer);
}

void global_logger::warnf(const char* format, ...) {
    if (log_level::warn < min_level_) return;
    va_list args;
    va_start(args, format);
    char buffer[4096];
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    log_impl(log_level::warn, buffer);
}

void global_logger::errorf(const char* format, ...) {
    if (log_level::error < min_level_) return;
    va_list args;
    va_start(args, format);
    char buffer[4096];
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    log_impl(log_level::error, buffer);
}

void global_logger::fatalf(const char* format, ...) {
    va_list args;
    va_start(args, format);
    char buffer[4096];
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    log_impl(log_level::fatal, buffer);
}

// ============================================================================
// Log section
// ============================================================================

log_section::log_section(const std::string& name) : name_(name), start_(std::chrono::steady_clock::now()) {
    global_logger::instance().info("Entering: " + name);
}

log_section::~log_section() {
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - start_).count();
    global_logger::instance().info("Exiting: " + name + " (took " + 
                                  std::to_string(duration) + "μs)");
}

// ============================================================================
// Arena allocator
// ============================================================================

arena::arena(size_t initial_size) {
    add_block(initial_size);
}

arena::~arena() {
    for (auto* block : blocks_) {
        delete[] block->data;
        delete block;
    }
}

void arena::add_block(size_t min_size) {
    size_t size = std::max(min_size, size_t(4096));
    auto* data = new uint8_t[size];
    auto* block = new block{data, size, nullptr};
    
    if (current_block_) {
        current_block_->next = block;
    }
    current_block_ = block;
    blocks_.push_back(block);
    current_pos_ = 0;
    total_size_ += size;
}

void* arena::alloc(size_t size, size_t alignment) {
    // Align current position
    size_t mod = current_pos_ % alignment;
    if (mod != 0) {
        current_pos_ += alignment - mod;
    }
    
    // Check if we need a new block
    if (current_pos_ + size > current_block_->size) {
        add_block(size + alignment);
    }
    
    void* ptr = current_block_->data + current_pos_;
    current_pos_ += size;
    
    return ptr;
}

char* arena::duplicate_string(const char* str) {
    size_t len = std::strlen(str);
    char* result = static_cast<char*>(alloc(len + 1, 1));
    std::memcpy(result, str, len + 1);
    return result;
}

char* arena::duplicate_string(const std::string& str) {
    return duplicate_string(str.c_str());
}

void arena::reset() {
    current_block_ = blocks_.front();
    current_pos_ = 0;
}

// ============================================================================
// Timer
// ============================================================================

timer::timer() : start_(clock::now()), end_(clock::now()) {}

scoped_timer::scoped_timer(const std::string& name) : name_(name) {
    start();
}

scoped_timer::~scoped_timer() {
    stop();
    global_logger::instance().info(name_ + ": " + 
                                  std::to_string(elapsed_ms()) + "ms");
}

// ============================================================================
// Helper functions
// ============================================================================

const char* log_level_name(log_level level) {
    switch (level) {
        case log_level::trace: return "TRACE";
        case log_level::debug: return "DEBUG";
        case log_level::info: return "INFO";
        case log_level::warn: return "WARN";
        case log_level::error: return "ERROR";
        case log_level::fatal: return "FATAL";
        default: return "UNKNOWN";
    }
}

} // namespace nexuscore::utils
