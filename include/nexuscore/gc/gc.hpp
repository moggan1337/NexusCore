#pragma once

/**
 * @file gc.hpp
 * @brief Garbage collection support for WebAssembly GC proposal
 */

#include "../types.hpp"
#include "../value.hpp"
#include <vector>
#include <memory>
#include <functional>
#include <unordered_map>
#include <unordered_set>

namespace nexuscore::gc {

// Forward declarations
class gc_heap;

/**
 * @brief GC managed object header
 */
struct gc_object_header {
    size_t size;
    uint32_t type_id;
    bool marked : 1;
    bool pinned : 1;
    bool finalizable : 1;
    gc_object_header* next;
    
    uint8_t* data() { return reinterpret_cast<uint8_t*>(this + 1); }
    const uint8_t* data() const { return reinterpret_cast<const uint8_t*>(this + 1); }
};

/**
 * @brief Reference to a GC object
 */
struct gc_ref {
    uintptr_t address;
    
    gc_ref() : address(0) {}
    explicit gc_ref(void* ptr) : address(reinterpret_cast<uintptr_t>(ptr)) {}
    
    bool is_null() const { return address == 0; }
    gc_object_header* get() const { 
        return reinterpret_cast<gc_object_header*>(address - sizeof(gc_object_header)); 
    }
    
    explicit operator bool() const { return !is_null(); }
    explicit operator void*() const { return reinterpret_cast<void*>(address); }
};

/**
 * @brief GC type descriptor
 */
struct gc_type_descriptor {
    uint32_t id;
    std::string name;
    size_t size;
    std::vector<field_descriptor> fields;
    bool is_struct;
    bool is_array;
    val_type element_type;
    
    struct field_descriptor {
        uint32_t offset;
        val_type type;
        bool mutable_;
    };
    
    gc_type_descriptor() : id(0), size(0), is_struct(false), is_array(false),
                          element_type(val_type::i32) {}
};

/**
 * @brief Garbage collector
 * 
 * Implements a generational GC with:
 * - Mark-and-sweep collection
 * - Write barriers for intergenerational references
 * - Incremental marking
 * - Concurrent marking support
 */
class collector {
public:
    /**
     * @brief GC configuration
     */
    struct config {
        size_t heap_size = NEXUSCORE_GC_HEAP_SIZE;
        size_t min_alloc_size = 16;
        size_t max_alloc_size = 1024 * 1024;
        size_t gc_threshold_bytes = NEXUSCORE_GC_THRESHOLD * NEXUSCORE_GC_HEAP_SIZE / 100;
        size_t min_free_bytes = 1024 * 1024;
        int num_generations = 2;
        bool incremental_marking = false;
        bool concurrent_marking = false;
        bool precise_root_scanning = true;
    };
    
    explicit collector(const config& cfg = config{});
    ~collector();
    
    // Disable copying
    collector(const collector&) = delete;
    collector& operator=(const collector&) = delete;
    
    // ============================================================================
    // Allocation
    // ============================================================================
    
    /**
     * @brief Allocate a new object
     */
    gc_ref alloc(size_t size, uint32_t type_id);
    
    /**
     * @brief Allocate struct type
     */
    gc_ref alloc_struct(const gc_type_descriptor& type);
    
    /**
     * @brief Allocate array type
     */
    gc_ref alloc_array(const gc_type_descriptor& type, size_t length);
    
    /**
     * @brief Allocate i31 value
     */
    gc_ref alloc_i31(int32_t value);
    
    /**
     * @brief Get i31 value
     */
    int32_t get_i31(gc_ref ref) const;
    
    /**
     * @brief Free an object (if custom deallocator)
     */
    void free(gc_ref ref);
    
    // ============================================================================
    // Heap information
    // ============================================================================
    
    size_t heap_used() const { return heap_used_; }
    size_t heap_free() const { return heap_size_ - heap_used_; }
    size_t heap_size() const { return heap_size_; }
    double utilization() const { 
        return static_cast<double>(heap_used_) / static_cast<double>(heap_size_); 
    }
    
    // ============================================================================
    // Root scanning
    // ============================================================================
    
    /**
     * @brief Register a root reference
     */
    void register_root(gc_ref* ref);
    
    /**
     * @brief Unregister a root reference
     */
    void unregister_root(gc_ref* ref);
    
    /**
     * @brief Scan roots (called during GC)
     */
    void scan_roots(std::function<void(gc_ref*)> callback);
    
    /**
     * @brief Add a root set (for stack scanning)
     */
    void add_root_set(std::span<gc_ref*> roots);
    
    /**
     * @brief Clear root sets
     */
    void clear_roots();
    
    // ============================================================================
    // Collection
    // ============================================================================
    
    /**
     * @brief Perform garbage collection
     */
    void collect();
    
    /**
     * @brief Perform incremental collection step
     */
    void collect_incremental();
    
    /**
     * @brief Check if GC is needed and collect if so
     */
    void maybe_collect();
    
    /**
     * @brief Force collection regardless of threshold
     */
    void force_collect();
    
    // ============================================================================
    // Write barrier
    // ============================================================================
    
    /**
     * @brief Write barrier for root writes
     */
    void write_barrier_root(gc_ref* slot, gc_ref new_value);
    
    /**
     * @brief Write barrier for heap writes
     */
    void write_barrier_heap(gc_ref* slot, gc_ref new_value);
    
    /**
     * @brief Read barrier
     */
    gc_ref read_barrier(gc_ref ref);
    
    /**
     * @brief Enable/disable barriers
     */
    void enable_barriers() { barriers_enabled_ = true; }
    void disable_barriers() { barriers_enabled_ = false; }
    bool barriers_enabled() const { return barriers_enabled_; }
    
    // ============================================================================
    // Object operations
    // ============================================================================
    
    /**
     * @brief Mark object as reachable
     */
    void mark(gc_ref ref);
    
    /**
     * @brief Mark object as pinned (cannot be moved)
     */
    void pin(gc_ref ref);
    
    /**
     * @brief Unpin object
     */
    void unpin(gc_ref ref);
    
    /**
     * @brief Check if object is marked
     */
    bool is_marked(gc_ref ref) const;
    
    /**
     * @brief Check if object is pinned
     */
    bool is_pinned(gc_ref ref) const;
    
    // ============================================================================
    // Type information
    // ============================================================================
    
    /**
     * @brief Register a type
     */
    uint32_t register_type(const gc_type_descriptor& type);
    
    /**
     * @brief Get type descriptor
     */
    const gc_type_descriptor* get_type(uint32_t id) const;
    
    /**
     * @brief Get object type
     */
    uint32_t get_object_type(gc_ref ref) const;
    
    // ============================================================================
    // Statistics
    // ============================================================================
    
    struct stats {
        uint64_t collections = 0;
        uint64_t collections_incremental = 0;
        uint64_t bytes_allocated = 0;
        uint64_t bytes_freed = 0;
        uint64_t objects_allocated = 0;
        uint64_t objects_freed = 0;
        uint64_t write_barriers_triggered = 0;
        uint64_t read_barriers_triggered = 0;
        double last_collection_time_ms = 0.0;
        size_t peak_heap_used = 0;
    };
    
    stats get_stats() const;
    void reset_stats();
    
    // ============================================================================
    // Debugging
    // ============================================================================
    
    /**
     * @brief Dump GC heap state
     */
    void dump_state() const;
    
    /**
     * @brief Verify heap integrity
     */
    bool verify_heap() const;
    
    /**
     * @brief Enable GC logging
     */
    void set_logging(bool enabled) { logging_enabled_ = enabled; }
    
private:
    config config_;
    size_t heap_size_;
    size_t heap_used_ = 0;
    std::vector<uint8_t> heap_;
    
    gc_object_header* free_list_ = nullptr;
    size_t free_bytes_ = 0;
    
    std::vector<gc_ref*> root_set_;
    std::vector<std::span<gc_ref*>> root_sets_;
    
    std::unordered_map<uint32_t, gc_type_descriptor> types_;
    uint32_t next_type_id_ = 1;
    
    std::unordered_set<gc_object_header*> marked_objects_;
    std::vector<gc_object_header*> pending_finalization_;
    
    bool barriers_enabled_ = true;
    bool logging_enabled_ = false;
    bool collecting_ = false;
    
    stats stats_;
    
    gc_object_header* allocate_from_heap(size_t size);
    void add_to_free_list(gc_object_header* obj, size_t size);
    
    void mark_phase();
    void sweep_phase();
    void finalize_phase();
    
    void scan_object(gc_object_header* obj, std::function<void(gc_ref*)> callback);
    void scan_fields(gc_object_header* obj, std::function<void(gc_ref*)> callback);
};

/**
 * @brief GC heap for managed objects
 */
class gc_heap {
public:
    explicit gc_heap(size_t initial_size);
    ~gc_heap();
    
    void* allocate(size_t size);
    void deallocate(void* ptr);
    void clear();
    
    size_t size() const { return size_; }
    size_t used() const { return used_; }
    
private:
    size_t size_;
    size_t used_;
    std::vector<uint8_t> data_;
};

/**
 * @brief Scoped GC pause prevention
 */
class gc_pause_guard {
public:
    explicit gc_pause_guard(collector& gc) : gc_(gc), prev_(gc.barriers_enabled()) {
        gc_.disable_barriers();
    }
    
    ~gc_pause_guard() {
        if (prev_) gc_.enable_barriers();
    }
    
private:
    collector& gc_;
    bool prev_;
};

/**
 * @brief Reference handling helper
 */
class ref_manager {
public:
    ref_manager() = default;
    explicit ref_manager(collector& gc) : gc_(&gc) {}
    
    void set_collector(collector* gc) { gc_ = gc; }
    collector* get_collector() const { return gc_; }
    
    template<typename T>
    T* get(gc_ref ref) const {
        return static_cast<T*>(ref);
    }
    
    gc_ref make_ref(void* ptr) const {
        if (gc_) return gc_->alloc(sizeof(void*), 0);
        return gc_ref(ptr);
    }
    
    void update(gc_ref* slot, gc_ref new_val) {
        if (gc_) gc_->write_barrier_root(slot, new_val);
        else *slot = new_val;
    }
    
private:
    collector* gc_ = nullptr;
};

} // namespace nexuscore::gc
