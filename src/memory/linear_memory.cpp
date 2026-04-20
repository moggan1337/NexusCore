/**
 * @file linear_memory.cpp
 * @brief Linear memory implementation
 */

#include "nexuscore/memory/linear_memory.hpp"
#include "nexuscore/utils/logger.hpp"
#include <algorithm>
#include <cstring>

namespace nexuscore::memory {

linear_memory::linear_memory(uint32_t initial_pages, uint32_t max_pages)
    : max_pages_(max_pages) {
    if (initial_pages > 0) {
        data_.resize(static_cast<size_t>(initial_pages) * NEXUSCORE_PAGE_SIZE, 0);
    }
    update_stats();
}

linear_memory::~linear_memory() = default;

linear_memory::linear_memory(linear_memory&& other) noexcept
    : data_(std::move(other.data_)),
      max_pages_(other.max_pages_),
      discarded_pages_(std::move(other.discarded_pages_)),
      safety_stats_(other.safety_stats_),
      stats_(other.stats_) {
    other.max_pages_ = 0;
}

linear_memory& linear_memory::operator=(linear_memory&& other) noexcept {
    if (this != &other) {
        data_ = std::move(other.data_);
        max_pages_ = other.max_pages_;
        discarded_pages_ = std::move(other.discarded_pages_);
        safety_stats_ = other.safety_stats_;
        stats_ = other.stats_;
        other.max_pages_ = 0;
    }
    return *this;
}

std::optional<span<const uint8_t>> linear_memory::read(size_t offset, size_t size) const {
    if (!bounds_check(offset, size)) {
        safety_stats_.bounds_checks_failed++;
        return std::nullopt;
    }
    safety_stats_.bounds_checks_passed++;
    return span<const uint8_t>(data_.data() + offset, size);
}

std::optional<span<uint8_t>> linear_memory::write(size_t offset, size_t size) {
    if (!bounds_check(offset, size)) {
        safety_stats_.bounds_checks_failed++;
        return std::nullopt;
    }
    safety_stats_.bounds_checks_passed++;
    return span<uint8_t>(data_.data() + offset, size);
}

uint8_t linear_memory::get_byte(size_t offset) const {
    if (offset >= data_.size()) {
        safety_stats_.bounds_checks_failed++;
        return 0;
    }
    safety_stats_.bounds_checks_passed++;
    return data_[offset];
}

void linear_memory::set_byte(size_t offset, uint8_t byte) {
    if (offset >= data_.size()) {
        safety_stats_.bounds_checks_failed++;
        return;
    }
    safety_stats_.bounds_checks_passed++;
    data_[offset] = byte;
}

int32_t linear_memory::grow(uint32_t delta) {
    if (delta == 0) {
        return static_cast<int32_t>(pages());
    }
    
    // Check max pages
    uint64_t new_pages = static_cast<uint64_t>(pages()) + delta;
    if (max_pages_ > 0 && new_pages > max_pages_) {
        return -1;
    }
    
    // Check for overflow
    if (new_pages > (SIZE_MAX / NEXUSCORE_PAGE_SIZE)) {
        return -1;
    }
    
    size_t old_pages = pages();
    size_t new_size = static_cast<size_t>(new_pages) * NEXUSCORE_PAGE_SIZE;
    
    try {
        data_.resize(new_size, 0);
        
        // Update discarded pages if needed
        size_t old_num_pages = discarded_pages_.size();
        size_t new_num_pages = static_cast<size_t>(new_pages);
        if (new_num_pages > old_num_pages) {
            discarded_pages_.resize(new_num_pages, false);
        }
        
        update_stats();
        safety_stats_.memory_grows++;
        
        LOG_DEBUG("Memory grew from " + std::to_string(old_pages) + 
                  " to " + std::to_string(new_pages) + " pages");
        
        return static_cast<int32_t>(old_pages);
    } catch (const std::bad_alloc&) {
        return -1;
    }
}

bool linear_memory::can_grow(uint32_t delta) const {
    uint64_t new_pages = static_cast<uint64_t>(pages()) + delta;
    if (max_pages_ > 0 && new_pages > max_pages_) {
        return false;
    }
    return true;
}

size_t linear_memory::needed_bytes(size_t offset, size_t size) const {
    if (offset + size <= data_.size()) {
        return 0;
    }
    return (offset + size) - data_.size();
}

bool linear_memory::fill(size_t offset, uint8_t value, size_t size) {
    auto data = write(offset, size);
    if (!data) {
        return false;
    }
    std::fill(data->begin(), data->end(), value);
    return true;
}

bool linear_memory::copy(size_t dest, size_t src, size_t size) {
    // Check bounds for both source and destination
    if (!bounds_check(src, size) || !bounds_check(dest, size)) {
        return false;
    }
    
    // Check for overlapping regions
    if (dest < src + size && src < dest + size) {
        // Overlapping - use memmove
        std::memmove(data_.data() + dest, data_.data() + src, size);
    } else {
        // Non-overlapping - use memcpy
        std::memcpy(data_.data() + dest, data_.data() + src, size);
    }
    return true;
}

bool linear_memory::init_data(size_t dest, span<const uint8_t> data, size_t src, size_t size) {
    if (src + size > data.size()) {
        return false;
    }
    
    if (!bounds_check(dest, size)) {
        return false;
    }
    
    std::memcpy(data_.data() + dest, data.data() + src, size);
    return true;
}

void linear_memory::drop_data(size_t) {
    // Passive data segments don't need special handling
}

bool linear_memory::discard(size_t offset, size_t size) {
    size_t page_start = offset / NEXUSCORE_PAGE_SIZE;
    size_t page_end = (offset + size + NEXUSCORE_PAGE_SIZE - 1) / NEXUSCORE_PAGE_SIZE;
    
    if (page_end > discarded_pages_.size()) {
        discarded_pages_.resize(page_end, false);
    }
    
    for (size_t i = page_start; i < page_end; ++i) {
        discarded_pages_[i] = true;
    }
    
    return true;
}

bool linear_memory::bounds_check(size_t offset, size_t size) const {
    if (size == 0) return true;
    return offset + size <= data_.size();
}

linear_memory::safety_stats linear_memory::get_safety_stats() const {
    return safety_stats_;
}

linear_memory::stats linear_memory::get_stats() const {
    return stats_;
}

void linear_memory::update_stats() {
    stats_.current_bytes = data_.size();
    stats_.current_pages = pages();
    stats_.max_pages = max_pages_;
    if (max_pages_ > 0) {
        stats_.max_bytes = static_cast<size_t>(max_pages_) * NEXUSCORE_PAGE_SIZE;
    }
    stats_.total_allocated += data_.size();
    if (data_.size() > stats_.max_bytes) {
        stats_.max_bytes = data_.size();
    }
}

// ============================================================================
// Memory manager implementation
// ============================================================================

uint32_t memory_manager::create_memory(uint32_t initial_pages, uint32_t max_pages) {
    uint32_t idx = static_cast<uint32_t>(memories_.size());
    memories_.push_back(std::make_unique<linear_memory>(initial_pages, max_pages));
    return idx;
}

linear_memory* memory_manager::get_memory(uint32_t index) {
    if (index >= memories_.size()) {
        return nullptr;
    }
    return memories_[index].get();
}

const linear_memory* memory_manager::get_memory(uint32_t index) const {
    if (index >= memories_.size()) {
        return nullptr;
    }
    return memories_[index].get();
}

void memory_manager::delete_memory(uint32_t index) {
    if (index < memories_.size()) {
        memories_.erase(memories_.begin() + index);
    }
}

void memory_manager::clear() {
    memories_.clear();
}

} // namespace nexuscore::memory
