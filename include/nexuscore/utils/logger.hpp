#pragma once

/**
 * @file logger.hpp
 * @brief Logging utilities
 */

#include <string>
#include <memory>
#include <functional>
#include <iostream>
#include <sstream>
#include <chrono>
#include <cstdarg>

namespace nexuscore::utils {

/**
 * @brief Log levels
 */
enum class log_level {
    trace = 0,
    debug = 1,
    info = 2,
    warn = 3,
    error = 4,
    fatal = 5,
};

const char* log_level_name(log_level level);

/**
 * @brief Logger interface
 */
class logger {
public:
    virtual ~logger() = default;
    virtual void log(log_level level, const std::string& message) = 0;
    virtual void logf(log_level level, const char* format, ...) = 0;
};

/**
 * @brief Stream logger (writes to stdout/stderr/file)
 */
class stream_logger : public logger {
public:
    explicit stream_logger(FILE* stream, log_level min_level = log_level::info);
    void log(log_level level, const std::string& message) override;
    void logf(log_level level, const char* format, ...) override;
    
private:
    FILE* stream_;
    log_level min_level_;
};

/**
 * @brief Callback logger
 */
class callback_logger : public logger {
public:
    using callback_type = std::function<void(log_level, const std::string&)>;
    
    explicit callback_logger(callback_type callback);
    void log(log_level level, const std::string& message) override;
    void logf(log_level level, const char* format, ...) override;
    
private:
    callback_type callback_;
};

/**
 * @brief Null logger (discards all output)
 */
class null_logger : public logger {
public:
    void log(log_level, const std::string&) override {}
    void logf(log_level, const char*, ...) override {}
};

/**
 * @brief Global logger singleton
 */
class global_logger {
public:
    static global_logger& instance();
    
    void set_logger(std::unique_ptr<logger> logger);
    logger* get_logger() const { return logger_.get(); }
    
    void set_level(log_level level) { min_level_ = level; }
    log_level get_level() const { return min_level_; }
    
    void trace(const std::string& msg);
    void debug(const std::string& msg);
    void info(const std::string& msg);
    void warn(const std::string& msg);
    void error(const std::string& msg);
    void fatal(const std::string& msg);
    
    void tracef(const char* format, ...);
    void debugf(const char* format, ...);
    void infof(const char* format, ...);
    void warnf(const char* format, ...);
    void errorf(const char* format, ...);
    void fatalf(const char* format, ...);
    
    // Stream-style logging
    template<typename... Args>
    void log(log_level level, Args&&... args) {
        std::ostringstream oss;
        (oss << ... << args);
        log_impl(level, oss.str());
    }
    
private:
    global_logger();
    
    void log_impl(log_level level, const std::string& msg);
    
    std::unique_ptr<logger> logger_;
    log_level min_level_ = log_level::info;
};

/**
 * @brief Scoped log section
 */
class log_section {
public:
    explicit log_section(const std::string& name);
    ~log_section();
    
private:
    std::string name_;
    std::chrono::steady_clock::time_point start_;
};

#define LOG_TRACE(msg) nexuscore::utils::global_logger::instance().trace(msg)
#define LOG_DEBUG(msg) nexuscore::utils::global_logger::instance().debug(msg)
#define LOG_INFO(msg) nexuscore::utils::global_logger::instance().info(msg)
#define LOG_WARN(msg) nexuscore::utils::global_logger::instance().warn(msg)
#define LOG_ERROR(msg) nexuscore::utils::global_logger::instance().error(msg)
#define LOG_FATAL(msg) nexuscore::utils::global_logger::instance().fatal(msg)

#define LOG_TRACE_F(...) nexuscore::utils::global_logger::instance().tracef(__VA_ARGS__)
#define LOG_DEBUG_F(...) nexuscore::utils::global_logger::instance().debugf(__VA_ARGS__)
#define LOG_INFO_F(...) nexuscore::utils::global_logger::instance().infof(__VA_ARGS__)
#define LOG_WARN_F(...) nexuscore::utils::global_logger::instance().warnf(__VA_ARGS__)
#define LOG_ERROR_F(...) nexuscore::utils::global_logger::instance().errorf(__VA_ARGS__)
#define LOG_FATAL_F(...) nexuscore::utils::global_logger::instance().fatalf(__VA_ARGS__)

/**
 * @brief Arena allocator
 */
class arena {
public:
    explicit arena(size_t initial_size = 4096);
    ~arena();
    
    // Disable copying
    arena(const arena&) = delete;
    arena& operator=(const arena&) = delete;
    
    /**
     * @brief Allocate from arena
     */
    void* alloc(size_t size, size_t alignment = 8);
    
    /**
     * @brief Allocate and construct object
     */
    template<typename T, typename... Args>
    T* make(Args&&... args) {
        void* mem = alloc(sizeof(T), alignof(T));
        return new (mem) T(std::forward<Args>(args)...);
    }
    
    /**
     * @brief Allocate array
     */
    template<typename T>
    T* make_array(size_t count) {
        void* mem = alloc(sizeof(T) * count, alignof(T));
        T* ptr = static_cast<T*>(mem);
        for (size_t i = 0; i < count; ++i) {
            new (&ptr[i]) T();
        }
        return ptr;
    }
    
    /**
     * @brief Allocate and copy
     */
    template<typename T>
    T* duplicate(const T* src, size_t count) {
        void* mem = alloc(sizeof(T) * count, alignof(T));
        T* ptr = static_cast<T*>(mem);
        for (size_t i = 0; i < count; ++i) {
            new (&ptr[i]) T(src[i]);
        }
        return ptr;
    }
    
    /**
     * @brief Duplicate string
     */
    char* duplicate_string(const char* str);
    char* duplicate_string(const std::string& str);
    
    /**
     * @brief Reset arena (deallocate all)
     */
    void reset();
    
    /**
     * @brief Get total allocated size
     */
    size_t size() const { return total_size_; }
    
    /**
     * @brief Get used size
     */
    size_t used() const { return current_pos_; }
    
    /**
     * @brief Get available size
     */
    size_t available() const { return total_size_ - current_pos_; }
    
private:
    struct block {
        uint8_t* data;
        size_t size;
        block* next;
    };
    
    void add_block(size_t min_size);
    
    std::vector<block*> blocks_;
    block* current_block_ = nullptr;
    size_t current_pos_ = 0;
    size_t total_size_ = 0;
};

/**
 * @brief Timer for benchmarking
 */
class timer {
public:
    using clock = std::chrono::steady_clock;
    using duration = std::chrono::duration<double, std::milli>;
    
    timer() { start(); }
    
    void start() { start_ = clock::now(); }
    void stop() { end_ = clock::now(); }
    
    double elapsed_ms() const {
        return std::chrono::duration_cast<duration>(end_ - start_).count();
    }
    
    double elapsed_ns() const {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(end_ - start_).count();
    }
    
    double restart() {
        double e = elapsed_ms();
        start();
        return e;
    }
    
private:
    clock::time_point start_;
    clock::time_point end_;
};

/**
 * @brief Scoped timer (automatically reports on destruction)
 */
class scoped_timer : public timer {
public:
    explicit scoped_timer(const std::string& name);
    ~scoped_timer();
    
private:
    std::string name_;
};

} // namespace nexuscore::utils
