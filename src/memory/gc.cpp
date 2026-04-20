/**
 * @file gc.cpp
 * @brief Garbage collector implementation
 */

#include "nexuscore/gc/gc.hpp"
#include "nexuscore/utils/logger.hpp"
#include <cstring>

namespace nexuscore::gc {

// ============================================================================
// Collector implementation
// ============================================================================

collector::collector(const config& cfg) : config_(cfg) {
    heap_size_ = cfg.heap_size;
    heap_.resize(heap_size_);
    free_bytes_ = heap_size_;
    
    LOG_DEBUG("GC initialized with heap size: " + std::to_string(heap_size_));
}

collector::~collector() = default;

gc_ref collector::alloc(size_t size, uint32_t type_id) {
    // Align size
    size_t aligned_size = (size + 7) & ~7;
    
    // Check if we need to collect
    if (heap_used_ + aligned_size > config_.gc_threshold_bytes) {
        maybe_collect();
    }
    
    // Try to allocate from heap
    gc_object_header* obj = allocate_from_heap(aligned_size);
    
    if (!obj) {
        // Out of memory, force collection and retry
        force_collect();
        obj = allocate_from_heap(aligned_size);
        
        if (!obj) {
            // Still out of memory
            LOG_ERROR("GC: Out of memory after collection");
            return gc_ref{};
        }
    }
    
    // Initialize object header
    obj->size = aligned_size;
    obj->type_id = type_id;
    obj->marked = false;
    obj->pinned = false;
    obj->finalizable = false;
    
    // Calculate address (after header)
    uintptr_t addr = reinterpret_cast<uintptr_t>(obj) + sizeof(gc_object_header);
    
    heap_used_ += aligned_size;
    stats_.objects_allocated++;
    stats_.bytes_allocated += aligned_size;
    
    return gc_ref(reinterpret_cast<void*>(addr));
}

gc_ref collector::alloc_struct(const gc_type_descriptor& type) {
    return alloc(type.size, type.id);
}

gc_ref collector::alloc_array(const gc_type_descriptor& type, size_t length) {
    size_t total_size = type.size * length;
    return alloc(total_size, type.id);
}

gc_ref collector::alloc_i31(int32_t value) {
    // I31 values are stored directly in the reference
    uintptr_t ref = (static_cast<uintptr_t>(value) << 1) | 1;
    return gc_ref(reinterpret_cast<void*>(ref));
}

int32_t collector::get_i31(gc_ref ref) const {
    uintptr_t addr = ref.address;
    if ((addr & 1) == 0) {
        return 0; // Not an i31
    }
    return static_cast<int32_t>(addr >> 1);
}

void collector::free(gc_ref ref) {
    gc_object_header* obj = ref.get();
    if (!obj || obj->size == 0) return;
    
    // Add to free list
    add_to_free_list(obj, obj->size);
    
    heap_used_ -= obj->size;
    stats_.objects_freed++;
    stats_.bytes_freed += obj->size;
    obj->size = 0;
}

void collector::register_root(gc_ref* ref) {
    root_set_.push_back(ref);
}

void collector::unregister_root(gc_ref* ref) {
    auto it = std::find(root_set_.begin(), root_set_.end(), ref);
    if (it != root_set_.end()) {
        root_set_.erase(it);
    }
}

void collector::scan_roots(std::function<void(gc_ref*)> callback) {
    for (auto* ref : root_set_) {
        callback(ref);
    }
    
    for (auto& span : root_sets_) {
        for (auto* ref : span) {
            callback(ref);
        }
    }
}

void collector::add_root_set(std::span<gc_ref*> roots) {
    root_sets_.push_back(roots);
}

void collector::clear_roots() {
    root_set_.clear();
    root_sets_.clear();
}

void collector::collect() {
    if (collecting_) return;
    collecting_ = true;
    
    auto start = std::chrono::high_resolution_clock::now();
    
    mark_phase();
    sweep_phase();
    finalize_phase();
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    
    stats_.last_collection_time_ms = duration.count() / 1000.0;
    stats_.collections++;
    
    collecting_ = false;
    
    if (logging_enabled_) {
        LOG_DEBUG("GC collection completed in " + 
                 std::to_string(stats_.last_collection_time_ms) + "ms");
    }
}

void collector::collect_incremental() {
    // Incremental collection - process a portion of the heap
    if (!collecting_) {
        collecting_ = true;
        marked_objects_.clear();
    }
    
    // Process a batch of objects
    size_t batch_size = 100;
    size_t processed = 0;
    
    // This is a simplified implementation
    // Real incremental GC would use write barriers and mark bits
    
    if (processed >= batch_size) {
        stats_.collections_incremental++;
    }
}

void collector::maybe_collect() {
    if (heap_used_ >= config_.gc_threshold_bytes) {
        collect();
    }
}

void collector::force_collect() {
    // Disable barriers during forced collection
    bool prev_barriers = barriers_enabled_;
    barriers_enabled_ = false;
    
    collect();
    
    barriers_enabled_ = prev_barriers;
}

void collector::write_barrier_root(gc_ref* slot, gc_ref new_value) {
    if (!barriers_enabled_) {
        *slot = new_value;
        return;
    }
    
    stats_.write_barriers_triggered++;
    
    // Simple write barrier - just mark the slot
    if (!new_value.is_null()) {
        mark(new_value);
    }
    
    *slot = new_value;
}

void collector::write_barrier_heap(gc_ref*, gc_ref) {
    if (barriers_enabled_) {
        stats_.write_barriers_triggered++;
    }
}

gc_ref collector::read_barrier(gc_ref ref) {
    if (ref.is_null()) return ref;
    
    if (barriers_enabled_) {
        stats_.read_barriers_triggered++;
        if (!is_marked(ref)) {
            mark(ref);
        }
    }
    
    return ref;
}

void collector::mark(gc_ref ref) {
    if (ref.is_null()) return;
    
    gc_object_header* obj = ref.get();
    if (obj->marked) return;
    
    obj->marked = true;
    marked_objects_.insert(obj);
}

void collector::pin(gc_ref ref) {
    if (ref.is_null()) return;
    gc_object_header* obj = ref.get();
    obj->pinned = true;
}

void collector::unpin(gc_ref ref) {
    if (ref.is_null()) return;
    gc_object_header* obj = ref.get();
    obj->pinned = false;
}

bool collector::is_marked(gc_ref ref) const {
    if (ref.is_null()) return false;
    gc_object_header* obj = ref.get();
    return obj->marked;
}

bool collector::is_pinned(gc_ref ref) const {
    if (ref.is_null()) return false;
    gc_object_header* obj = ref.get();
    return obj->pinned;
}

uint32_t collector::register_type(const gc_type_descriptor& type) {
    uint32_t id = next_type_id_++;
    types_[id] = type;
    return id;
}

const gc_type_descriptor* collector::get_type(uint32_t id) const {
    auto it = types_.find(id);
    if (it != types_.end()) {
        return &it->second;
    }
    return nullptr;
}

uint32_t collector::get_object_type(gc_ref ref) const {
    if (ref.is_null()) return 0;
    gc_object_header* obj = ref.get();
    return obj->type_id;
}

collector::stats collector::get_stats() const {
    stats_.peak_heap_used = std::max(stats_.peak_heap_used, heap_used_);
    return stats_;
}

void collector::reset_stats() {
    stats_ = stats{};
}

void collector::dump_state() const {
    LOG_DEBUG("GC State:");
    LOG_DEBUG("  Heap size: " + std::to_string(heap_size_));
    LOG_DEBUG("  Heap used: " + std::to_string(heap_used_));
    LOG_DEBUG("  Free: " + std::to_string(free_bytes_));
    LOG_DEBUG("  Collections: " + std::to_string(stats_.collections));
    LOG_DEBUG("  Objects allocated: " + std::to_string(stats_.objects_allocated));
    LOG_DEBUG("  Objects freed: " + std::to_string(stats_.objects_freed));
}

bool collector::verify_heap() const {
    // Basic heap verification
    if (heap_used_ > heap_size_) {
        LOG_ERROR("GC: Heap corruption detected - used > size");
        return false;
    }
    return true;
}

gc_object_header* collector::allocate_from_heap(size_t size) {
    // Try free list first
    if (free_list_ && free_list_->size >= size) {
        gc_object_header* obj = free_list_;
        free_list_ = free_list_->next;
        free_bytes_ -= size;
        return obj;
    }
    
    // Try to allocate from heap
    if (heap_used_ + size > heap_size_) {
        return nullptr;
    }
    
    gc_object_header* obj = reinterpret_cast<gc_object_header*>(heap_.data() + heap_used_);
    heap_used_ += size;
    return obj;
}

void collector::add_to_free_list(gc_object_header* obj, size_t size) {
    obj->size = size;
    obj->next = free_list_;
    free_list_ = obj;
    free_bytes_ += size;
}

void collector::mark_phase() {
    marked_objects_.clear();
    
    // Mark all roots
    scan_roots([this](gc_ref* ref) {
        if (!ref->is_null()) {
            mark(*ref);
        }
    });
    
    // Iterate over marked objects and mark their references
    // This is a simplified implementation
}

void collector::sweep_phase() {
    size_t pos = 0;
    
    while (pos < heap_used_) {
        gc_object_header* obj = reinterpret_cast<gc_object_header*>(heap_.data() + pos);
        
        if (obj->marked) {
            obj->marked = false; // Reset for next collection
        } else if (!obj->pinned) {
            // Object is garbage - free it
            size_t size = obj->size;
            add_to_free_list(obj, size);
            heap_used_ -= size;
            stats_.objects_freed++;
            stats_.bytes_freed += size;
            
            // If we freed an object, don't advance position
            // as the next object starts here
        } else {
            // Pinned object, keep it but don't mark
            pos += obj->size + sizeof(gc_object_header);
        }
        
        if (obj->size == 0) {
            // This shouldn't happen in normal operation
            break;
        }
    }
}

void collector::finalize_phase() {
    // Run finalizers for objects that need them
    for (gc_object_header* obj : pending_finalization_) {
        // Call finalizer
    }
    pending_finalization_.clear();
}

void collector::scan_object(gc_object_header* obj, std::function<void(gc_ref*)> callback) {
    // Scan object for references
}

void collector::scan_fields(gc_object_header* obj, std::function<void(gc_ref*)> callback) {
    // Scan object fields for references
}

// ============================================================================
// gc_heap implementation
// ============================================================================

gc_heap::gc_heap(size_t initial_size) : size_(initial_size), used_(0) {
    data_.resize(initial_size);
}

gc_heap::~gc_heap() = default;

void* gc_heap::allocate(size_t size) {
    if (used_ + size > size_) {
        return nullptr;
    }
    
    void* ptr = data_.data() + used_;
    used_ += size;
    return ptr;
}

void gc_heap::deallocate(void*) {
    // Simple heap - no deallocation
}

void gc_heap::clear() {
    used_ = 0;
}

} // namespace nexuscore::gc
