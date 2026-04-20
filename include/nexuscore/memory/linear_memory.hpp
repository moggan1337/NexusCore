#pragma once

/**
 * @file linear_memory.hpp
 * @brief WebAssembly linear memory management
 */

#include "../types.hpp"
#include <vector>
#include <memory>
#include <optional>
#include <cstddef>
#include <cstdint>

namespace nexuscore::memory {

/**
 * @brief Linear memory for WebAssembly
 * 
 * Implements the WebAssembly linear memory model with:
 * - Growable memory pages
 * - Bounds checking
 * - Memory safety
 * - Bulk memory operations
 */
class linear_memory {
public:
    /**
     * @brief Construct linear memory
     * @param initial_pages Initial memory size in pages (64KB each)
     * @param max_pages Maximum memory size in pages (0 = unlimited)
     */
    linear_memory(uint32_t initial_pages = 0, uint32_t max_pages = 0);
    ~linear_memory();
    
    // Disable copying, enable moving
    linear_memory(const linear_memory&) = delete;
    linear_memory& operator=(const linear_memory&) = delete;
    linear_memory(linear_memory&&) noexcept;
    linear_memory& operator=(linear_memory&&) noexcept;
    
    // ============================================================================
    // Memory access
    // ============================================================================
    
    /**
     * @brief Read bytes from memory
     * @param offset Starting offset
     * @param size Number of bytes to read
     * @return Span of bytes, or nullopt if out of bounds
     */
    std::optional<span<const uint8_t>> read(size_t offset, size_t size) const;
    std::optional<span<uint8_t>> write(size_t offset, size_t size);
    
    /**
     * @brief Read a value from memory
     */
    template<typename T>
    std::optional<T> read(size_t offset) const {
        auto data = read(offset, sizeof(T));
        if (!data) return std::nullopt;
        T value{};
        std::memcpy(&value, data->data(), sizeof(T));
        return value;
    }
    
    /**
     * @brief Write a value to memory
     */
    template<typename T>
    bool write(size_t offset, T value) {
        auto data = write(offset, sizeof(T));
        if (!data) return false;
        std::memcpy(data->data(), &value, sizeof(T));
        return true;
    }
    
    /**
     * @brief Get byte at offset
     */
    uint8_t get_byte(size_t offset) const;
    
    /**
     * @brief Set byte at offset
     */
    void set_byte(size_t offset, uint8_t byte);
    
    /**
     * @brief Get pointer to memory data
     */
    uint8_t* data() { return data_.data(); }
    const uint8_t* data() const { return data_.data(); }
    
    // ============================================================================
    // Memory size
    // ============================================================================
    
    /**
     * @brief Get current memory size in bytes
     */
    size_t size() const { return data_.size(); }
    
    /**
     * @brief Get current memory size in pages
     */
    uint32_t pages() const { return static_cast<uint32_t>(data_.size() / NEXUSCORE_PAGE_SIZE); }
    
    /**
     * @brief Get maximum memory size in pages
     */
    uint32_t max_pages() const { return max_pages_; }
    
    /**
     * @brief Get memory size limit in bytes
     */
    size_t max_bytes() const {
        return max_pages_ > 0 ? static_cast<size_t>(max_pages_) * NEXUSCORE_PAGE_SIZE : SIZE_MAX;
    }
    
    // ============================================================================
    // Memory growth
    // ============================================================================
    
    /**
     * @brief Grow memory by delta pages
     * @param delta Number of pages to add
     * @return Previous page count, or -1 on failure
     */
    int32_t grow(uint32_t delta);
    
    /**
     * @brief Check if memory can be grown by delta pages
     */
    bool can_grow(uint32_t delta) const;
    
    /**
     * @brief Get bytes needed to accommodate a size
     */
    size_t needed_bytes(size_t offset, size_t size) const;
    
    // ============================================================================
    // Bulk memory operations
    // ============================================================================
    
    /**
     * @brief Memory fill (mem.fill)
     */
    bool fill(size_t offset, uint8_t value, size_t size);
    
    /**
     * @brief Memory copy (memcpy)
     */
    bool copy(size_t dest, size_t src, size_t size);
    
    /**
     * @brief Memory init (mem.init)
     */
    bool init_data(size_t dest, span<const uint8_t> data, size_t src, size_t size);
    
    /**
     * @brief Data drop (data.drop)
     */
    void drop_data(size_t segment_id);
    
    /**
     * @brief Memory discard (memory.discard)
     */
    bool discard(size_t offset, size_t size);
    
    // ============================================================================
    // Safety
    // ============================================================================
    
    /**
     * @brief Check if offset/size is within bounds
     */
    bool bounds_check(size_t offset, size_t size) const;
    
    /**
     * @brief Check if memory is contiguous
     */
    bool is_contiguous() const { return true; }
    
    /**
     * @brief Get memory safety statistics
     */
    struct safety_stats {
        uint64_t bounds_checks_passed = 0;
        uint64_t bounds_checks_failed = 0;
        uint64_t memory_grows = 0;
        size_t current_size = 0;
    };
    
    safety_stats get_safety_stats() const;
    
    // ============================================================================
    // Statistics
    // ============================================================================
    
    struct stats {
        size_t current_bytes = 0;
        size_t max_bytes = 0;
        uint32_t current_pages = 0;
        uint32_t max_pages = 0;
        uint32_t grow_count = 0;
        size_t total_allocated = 0;
    };
    
    stats get_stats() const;
    
private:
    std::vector<uint8_t> data_;
    uint32_t max_pages_ = 0;
    std::vector<bool> discarded_pages_;
    
    safety_stats safety_stats_;
    stats stats_;
    
    void update_stats();
};

/**
 * @brief Memory manager for multiple memories
 */
class memory_manager {
public:
    memory_manager() = default;
    
    /**
     * @brief Create a new memory
     */
    uint32_t create_memory(uint32_t initial_pages = 0, uint32_t max_pages = 0);
    
    /**
     * @brief Get memory by index
     */
    linear_memory* get_memory(uint32_t index);
    const linear_memory* get_memory(uint32_t index) const;
    
    /**
     * @brief Delete a memory
     */
    void delete_memory(uint32_t index);
    
    /**
     * @brief Get number of memories
     */
    size_t memory_count() const { return memories_.size(); }
    
    /**
     * @brief Clear all memories
     */
    void clear();
    
private:
    std::vector<std::unique_ptr<linear_memory>> memories_;
};

} // namespace nexuscore::memory
