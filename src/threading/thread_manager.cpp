/**
 * @file thread_manager.cpp
 * @brief Thread manager implementation
 */

#include "nexuscore/threading/thread_manager.hpp"
#include "nexuscore/utils/logger.hpp"
#include <pthread.h>
#include <unistd.h>
#include <sched.h>

namespace nexuscore::threading {

// ============================================================================
// Thread control block
// ============================================================================

thread_control_block::~thread_control_block() {
    if (handle.joinable()) {
        handle.detach();
    }
}

// ============================================================================
// Thread manager implementation
// ============================================================================

thread_manager::thread_manager(const config& cfg) : config_(cfg) {
    LOG_DEBUG("Thread manager initialized with max threads: " + 
              std::to_string(cfg.max_threads));
}

thread_manager::~thread_manager() {
    shutting_down_.store(true);
    
    // Wait for all threads to terminate
    {
        std::unique_lock lock(threads_mutex_);
        for (auto& [id, tcb] : threads_) {
            if (tcb->handle.joinable()) {
                tcb->handle.detach();
            }
        }
        threads_.clear();
    }
    
    // Clean up TLS
    for (auto& [key, slots] : tls_slots_) {
        std::lock_guard lock(slots.first);
    }
    tls_slots_.clear();
}

thread_id thread_manager::create_thread(void (*entry)(void*), void* data, size_t stack_size) {
    if (active_thread_count() >= config_.max_threads) {
        LOG_ERROR("Maximum thread count reached");
        return INVALID_THREAD_ID;
    }
    
    thread_id id = generate_thread_id();
    auto tcb = std::make_unique<thread_control_block>();
    tcb->id = id;
    tcb->entry_point = reinterpret_cast<void*>(entry);
    tcb->thread_data = data;
    
    if (stack_size == 0) {
        stack_size = config_.thread_stack_size;
    }
    tcb->stack.resize(stack_size);
    
    // Create the thread
    tcb->handle = std::thread([this, id, entry, data]() {
        current_thread_id_ = id;
        
        // Call entry point
        entry(data);
        
        // Mark as terminated
        {
            std::unique_lock lock(threads_mutex_);
            auto it = threads_.find(id);
            if (it != threads_.end()) {
                it->second->state = thread_state::terminated;
            }
        }
    });
    
    {
        std::unique_lock lock(threads_mutex_);
        threads_[id] = std::move(tcb);
    }
    
    stats_.threads_created++;
    
    return id;
}

thread_id thread_manager::create_thread(instance_ptr inst, uint32_t func_idx,
                                      const std::vector<value>& args) {
    // Create a thread for executing a WebAssembly function
    // This would integrate with the executor
    
    thread_id id = INVALID_THREAD_ID;
    
    return id;
}

bool thread_manager::join_thread(thread_id id, uint32_t timeout_ms) {
    std::unique_lock lock(threads_mutex_);
    auto it = threads_.find(id);
    
    if (it == threads_.end()) {
        return false;
    }
    
    lock.unlock();
    
    if (it->second->handle.joinable()) {
        if (timeout_ms > 0) {
            // Implement timeout
            std::this_thread::sleep_for(std::chrono::milliseconds(timeout_ms));
            return false;
        }
        it->second->handle.join();
    }
    
    return true;
}

void thread_manager::terminate_thread(thread_id id) {
    std::unique_lock lock(threads_mutex_);
    auto it = threads_.find(id);
    
    if (it != threads_.end()) {
        it->second->state = thread_state::terminated;
        if (it->second->handle.joinable()) {
            pthread_cancel(it->second->handle.native_handle());
        }
    }
}

void thread_manager::detach_thread(thread_id id) {
    std::unique_lock lock(threads_mutex_);
    auto it = threads_.find(id);
    
    if (it != threads_.end() && it->second->handle.joinable()) {
        it->second->handle.detach();
    }
}

thread_state thread_manager::get_thread_state(thread_id id) const {
    std::shared_lock lock(threads_mutex_);
    auto it = threads_.find(id);
    
    if (it != threads_.end()) {
        return it->second->state;
    }
    return thread_state::terminated;
}

thread_id thread_manager::current_thread_id() const {
    return MAIN_THREAD_ID;
}

void thread_manager::yield() {
    std::this_thread::yield();
    stats_.context_switches++;
}

void thread_manager::sleep(uint64_t duration_ns) {
    std::this_thread::sleep_for(std::chrono::nanoseconds(duration_ns));
}

size_t thread_manager::active_thread_count() const {
    std::shared_lock lock(threads_mutex_);
    size_t count = 0;
    for (const auto& [id, tcb] : threads_) {
        if (tcb->state == thread_state::running || 
            tcb->state == thread_state::waiting) {
            count++;
        }
    }
    return count;
}

// ============================================================================
// Atomic operations
// ============================================================================

void thread_manager::atomic_fence() {
    std::atomic_thread_fence(std::memory_order_seq_cst);
}

int32_t thread_manager::atomic_wait32(void* addr, int32_t expected, int64_t timeout_ns) {
    std::atomic<int32_t>* atomic = static_cast<std::atomic<int32_t>*>(addr);
    
    if (atomic->load() != expected) {
        return 0; // Value already changed
    }
    
    // Wait implementation would use platform-specific primitives
    // For now, use a simple busy-wait
    if (timeout_ns > 0) {
        std::this_thread::sleep_for(std::chrono::nanoseconds(timeout_ns));
    } else {
        // Infinite wait
        while (atomic->load() == expected) {
            std::this_thread::yield();
        }
    }
    
    return 1; // Wait completed
}

int32_t thread_manager::atomic_wait64(void* addr, int64_t expected, int64_t timeout_ns) {
    std::atomic<int64_t>* atomic = static_cast<std::atomic<int64_t>*>(addr);
    
    if (atomic->load() != expected) {
        return 0;
    }
    
    if (timeout_ns > 0) {
        std::this_thread::sleep_for(std::chrono::nanoseconds(timeout_ns));
    }
    
    return 1;
}

uint32_t thread_manager::atomic_notify(void* addr, uint32_t count) {
    // Notify waiting threads
    // Platform-specific implementation
    return count;
}

// ============================================================================
// TLS functions
// ============================================================================

uint32_t thread_manager::allocate_tls_key() {
    std::lock_guard lock(tls_mutex_);
    uint32_t key = next_tls_key_++;
    tls_slots_.emplace_back();
    return key;
}

void thread_manager::free_tls_key(uint32_t key) {
    std::lock_guard lock(tls_mutex_);
    if (key < tls_slots_.size()) {
        std::lock_guard lock(tls_slots_[key].first);
        tls_slots_[key].second.clear();
    }
}

void* thread_manager::get_tls_value(uint32_t key) {
    std::lock_guard lock(tls_mutex_);
    if (key >= tls_slots_.size()) return nullptr;
    
    std::lock_guard lock(tls_slots_[key].first);
    auto it = tls_slots_[key].second.find(current_thread_id());
    if (it != tls_slots_[key].second.end()) {
        return it->second;
    }
    return nullptr;
}

void thread_manager::set_tls_value(uint32_t key, void* value) {
    std::lock_guard lock(tls_mutex_);
    if (key >= tls_slots_.size()) return;
    
    std::lock_guard lock(tls_slots_[key].first);
    tls_slots_[key].second[current_thread_id()] = value;
}

// ============================================================================
// Shared memory
// ============================================================================

void thread_manager::register_shared_memory(mem_inst_ptr mem) {
    std::lock_guard lock(shared_memory_mutex_);
    shared_memory_regions_.push_back({mem->data_ptr(), mem});
}

void thread_manager::unregister_shared_memory(mem_inst_ptr mem) {
    std::lock_guard lock(shared_memory_mutex_);
    for (auto it = shared_memory_regions_.begin(); 
         it != shared_memory_regions_.end(); ++it) {
        if (it->second == mem) {
            shared_memory_regions_.erase(it);
            break;
        }
    }
}

mem_inst_ptr thread_manager::get_shared_memory(void* addr) {
    std::lock_guard lock(shared_memory_mutex_);
    for (auto& [base, mem] : shared_memory_regions_) {
        if (addr >= base && addr < base + mem->size()) {
            return mem;
        }
    }
    return nullptr;
}

// ============================================================================
// Suspend/Resume
// ============================================================================

void thread_manager::suspend(std::function<void()> resume_callback) {
    thread_id id = current_thread_id();
    
    std::unique_lock lock(threads_mutex_);
    auto it = threads_.find(id);
    if (it != threads_.end()) {
        it->second->suspended.store(true);
        it->second->resume_callback = resume_callback;
        it->second->state = thread_state::waiting;
    }
}

void thread_manager::resume(thread_id id) {
    std::unique_lock lock(threads_mutex_);
    auto it = threads_.find(id);
    if (it != threads_.end() && it->second->suspended.load()) {
        it->second->suspended.store(false);
        it->second->state = thread_state::running;
        
        if (it->second->resume_callback) {
            it->second->resume_callback();
        }
    }
}

bool thread_manager::is_suspended(thread_id id) const {
    std::shared_lock lock(threads_mutex_);
    auto it = threads_.find(id);
    if (it != threads_.end()) {
        return it->second->suspended.load();
    }
    return false;
}

// ============================================================================
// Helper functions
// ============================================================================

thread_control_block* thread_manager::get_thread(thread_id id) {
    auto it = threads_.find(id);
    if (it != threads_.end()) {
        return it->second.get();
    }
    return nullptr;
}

const thread_control_block* thread_manager::get_thread(thread_id id) const {
    auto it = threads_.find(id);
    if (it != threads_.end()) {
        return it->second.get();
    }
    return nullptr;
}

void thread_manager::cleanup_terminated_threads() {
    std::unique_lock lock(threads_mutex_);
    for (auto it = threads_.begin(); it != threads_.end(); ) {
        if (it->second->state == thread_state::terminated) {
            it = threads_.erase(it);
        } else {
            ++it;
        }
    }
}

thread_id thread_manager::generate_thread_id() {
    return next_thread_id_++;
}

thread_manager::stats thread_manager::get_stats() const {
    stats_.threads_active = active_thread_count();
    return stats_;
}

void thread_manager::reset_stats() {
    stats_ = stats{};
}

// ============================================================================
// Mutex implementation
// ============================================================================

thread_manager::mutex::mutex() : mutex_() {}

thread_manager::mutex::~mutex() = default;

void thread_manager::mutex::lock() {
    mutex_.lock();
}

bool thread_manager::mutex::try_lock() {
    return mutex_.try_lock();
}

void thread_manager::mutex::unlock() {
    mutex_.unlock();
}

// ============================================================================
// Shared mutex implementation
// ============================================================================

thread_manager::shared_mutex::shared_mutex() : mutex_() {}

thread_manager::shared_mutex::~shared_mutex() = default;

void thread_manager::shared_mutex::lock() {
    mutex_.lock();
}

bool thread_manager::shared_mutex::try_lock() {
    return mutex_.try_lock();
}

void thread_manager::shared_mutex::unlock() {
    mutex_.unlock();
}

void thread_manager::shared_mutex::lock_shared() {
    mutex_.lock_shared();
}

bool thread_manager::shared_mutex::try_lock_shared() {
    return mutex_.try_lock_shared();
}

void thread_manager::shared_mutex::unlock_shared() {
    mutex_.unlock_shared();
}

// ============================================================================
// Condition variable implementation
// ============================================================================

thread_manager::condition_variable::condition_variable() {}

thread_manager::condition_variable::~condition_variable() = default;

void thread_manager::condition_variable::wait(std::unique_lock<mutex>& lock) {
    cv_.wait(lock);
}

bool thread_manager::condition_variable::wait_for(std::unique_lock<mutex>& lock, 
                                                 uint64_t timeout_ns) {
    auto duration = timeout_ns > 0 ? 
        std::chrono::nanoseconds(timeout_ns) : 
        std::chrono::nanoseconds::max();
    
    return cv_.wait_for(lock, duration) == std::cv_status::no_timeout;
}

void thread_manager::condition_variable::notify_one() {
    cv_.notify_one();
}

void thread_manager::condition_variable::notify_all() {
    cv_.notify_all();
}

// ============================================================================
// Thread-local storage implementation
// ============================================================================

thread_local_storage::thread_local_storage() : entries_(nullptr) {}

thread_local_storage::~thread_local_storage() {
    clear();
}

void* thread_local_storage::get(uint32_t key) const {
    std::lock_guard lock(mutex_);
    for (auto* entry = entries_; entry; entry = entry->next) {
        if (entry->key == key) {
            return entry->value;
        }
    }
    return nullptr;
}

void thread_local_storage::set(uint32_t key, void* value) {
    std::lock_guard lock(mutex_);
    
    // Find existing entry
    for (auto* entry = entries_; entry; entry = entry->next) {
        if (entry->key == key) {
            entry->value = value;
            return;
        }
    }
    
    // Create new entry
    auto* entry = new tls_entry{key, value, entries_};
    entries_ = entry;
}

void thread_local_storage::del(uint32_t key) {
    std::lock_guard lock(mutex_);
    
    tls_entry** prev = &entries_;
    for (auto* entry = entries_; entry; entry = entry->next) {
        if (entry->key == key) {
            *prev = entry->next;
            delete entry;
            return;
        }
        prev = &entry->next;
    }
}

void thread_local_storage::clear() {
    std::lock_guard lock(mutex_);
    while (entries_) {
        auto* next = entries_->next;
        delete entries_;
        entries_ = next;
    }
}

// ============================================================================
// Thread priority guard
// ============================================================================

thread_priority_guard::thread_priority_guard(int priority) 
    : previous_priority_(0) {
#if defined(__linux__)
    struct sched_param param;
    param.sched_priority = priority;
    previous_priority_ = sched_getscheduler(0);
    sched_setscheduler(0, SCHED_FIFO, &param);
#endif
}

thread_priority_guard::~thread_priority_guard() {
#if defined(__linux__)
    struct sched_param param;
    param.sched_priority = 0;
    sched_setscheduler(0, SCHED_OTHER, &param);
#endif
}

} // namespace nexuscore::threading
