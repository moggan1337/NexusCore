#pragma once

/**
 * @file thread_manager.hpp
 * @brief WebAssembly threading support
 */

#include "../types.hpp"
#include "../instance.hpp"
#include <thread>
#include <mutex>
#include <shared_mutex>
#include <atomic>
#include <condition_variable>
#include <vector>
#include <unordered_map>
#include <functional>
#include <optional>

namespace nexuscore::threading {

// Thread ID type
using thread_id = uint32_t;
constexpr thread_id INVALID_THREAD_ID = 0;
constexpr thread_id MAIN_THREAD_ID = 1;

/**
 * @brief Thread state
 */
enum class thread_state {
    created,
    running,
    waiting,
    blocked,
    terminated,
};

/**
 * @brief Thread-local storage
 */
class thread_local_storage {
public:
    thread_local_storage();
    ~thread_local_storage();
    
    /**
     * @brief Get thread-local value
     */
    void* get(uint32_t key) const;
    
    /**
     * @brief Set thread-local value
     */
    void set(uint32_t key, void* value);
    
    /**
     * @brief Delete thread-local value
     */
    void del(uint32_t key);
    
    /**
     * @brief Clear all thread-local values
     */
    void clear();
    
private:
    struct tls_entry {
        uint32_t key;
        void* value;
        tls_entry* next;
    };
    
    tls_entry* entries_ = nullptr;
    std::mutex mutex_;
};

/**
 * @brief Thread control block
 */
struct thread_control_block {
    thread_id id;
    thread_state state = thread_state::created;
    std::thread handle;
    std::vector<uint8_t> stack;
    void* entry_point = nullptr;
    void* thread_data = nullptr;
    uint64_t stack_pointer = 0;
    uint64_t instruction_pointer = 0;
    
    // For JSPI (JavaScript Promise Integration)
    std::atomic<bool> suspended{false};
    std::function<void()> resume_callback;
    
    thread_control_block() = default;
    ~thread_control_block();
};

/**
 * @brief WebAssembly thread manager
 * 
 * Manages WebAssembly threads including:
 * - Thread creation and termination
 * - Shared memory support
 * - Atomic operations
 * - Wait/notify operations
 * - Thread-local storage
 */
class thread_manager {
public:
    /**
     * @brief Thread manager configuration
     */
    struct config {
        size_t max_threads = NEXUSCORE_MAX_THREADS;
        size_t thread_stack_size = NEXUSCORE_THREAD_STACK_SIZE;
        size_t max_concurrent_threads = 64;
        bool enable_thread_local_storage = true;
        bool enable_atomics = true;
        bool enable_shared_memory = true;
        bool enable_wait_notify = true;
    };
    
    explicit thread_manager(const config& cfg = config{});
    ~thread_manager();
    
    // ============================================================================
    // Thread management
    // ============================================================================
    
    /**
     * @brief Create a new WebAssembly thread
     * @return Thread ID, or INVALID_THREAD_ID on failure
     */
    thread_id create_thread(void (*entry)(void*), void* data, size_t stack_size = 0);
    
    /**
     * @brief Create a thread from a function instance
     */
    thread_id create_thread(instance_ptr inst, uint32_t func_idx, 
                           const std::vector<value>& args);
    
    /**
     * @brief Join a thread (wait for termination)
     */
    bool join_thread(thread_id id, uint32_t timeout_ms = 0);
    
    /**
     * @brief Terminate a thread
     */
    void terminate_thread(thread_id id);
    
    /**
     * @brief Detach a thread (allow it to clean up on termination)
     */
    void detach_thread(thread_id id);
    
    /**
     * @brief Get thread state
     */
    thread_state get_thread_state(thread_id id) const;
    
    /**
     * @brief Get current thread ID
     */
    thread_id current_thread_id() const;
    
    /**
     * @brief Yield execution to other threads
     */
    void yield();
    
    /**
     * @brief Sleep for duration
     */
    void sleep(uint64_t duration_ns);
    
    /**
     * @brief Get number of active threads
     */
    size_t active_thread_count() const;
    
    // ============================================================================
    // Thread synchronization
    // ============================================================================
    
    /**
     * @brief Mutex operations
     */
    class mutex {
    public:
        mutex();
        ~mutex();
        void lock();
        bool try_lock();
        void unlock();
    private:
        std::mutex mutex_;
    };
    
    /**
     * @brief Read-write mutex operations
     */
    class shared_mutex {
    public:
        shared_mutex();
        ~shared_mutex();
        void lock();
        bool try_lock();
        void unlock();
        void lock_shared();
        bool try_lock_shared();
        void unlock_shared();
    private:
        std::shared_mutex mutex_;
    };
    
    /**
     * @brief Condition variable
     */
    class condition_variable {
    public:
        condition_variable();
        ~condition_variable();
        void wait(std::unique_lock<mutex>& lock);
        bool wait_for(std::unique_lock<mutex>& lock, uint64_t timeout_ns);
        void notify_one();
        void notify_all();
    private:
        std::condition_variable_any cv_;
    };
    
    // ============================================================================
    // Atomic operations
    // ============================================================================
    
    /**
     * @brief Atomic load
     */
    template<typename T>
    T atomic_load(std::atomic<T>* obj) {
        return obj->load(std::memory_order_seq_cst);
    }
    
    /**
     * @brief Atomic store
     */
    template<typename T>
    void atomic_store(std::atomic<T>* obj, T val) {
        obj->store(val, std::memory_order_seq_cst);
    }
    
    /**
     * @brief Atomic fetch add
     */
    template<typename T>
    T atomic_fetch_add(std::atomic<T>* obj, T val) {
        return obj->fetch_add(val, std::memory_order_seq_cst);
    }
    
    /**
     * @brief Atomic fetch sub
     */
    template<typename T>
    T atomic_fetch_sub(std::atomic<T>* obj, T val) {
        return obj->fetch_sub(val, std::memory_order_seq_cst);
    }
    
    /**
     * @brief Atomic compare exchange
     */
    template<typename T>
    bool atomic_compare_exchange(std::atomic<T>* obj, T* expected, T desired) {
        return obj->compare_exchange_strong(*expected, desired);
    }
    
    // WASM-specific atomic operations
    void atomic_fence();
    
    template<typename T>
    T atomic_load_relaxed(std::atomic<T>* obj) {
        return obj->load(std::memory_order_relaxed);
    }
    
    template<typename T>
    void atomic_store_relaxed(std::atomic<T>* obj, T val) {
        obj->store(val, std::memory_order_relaxed);
    }
    
    // ============================================================================
    // Memory ordering helpers
    // ============================================================================
    
    static constexpr auto memory_order_relaxed = std::memory_order_relaxed;
    static constexpr auto memory_order_acquire = std::memory_order_acquire;
    static constexpr auto memory_order_release = std::memory_order_release;
    static constexpr auto memory_order_acq_rel = std::memory_order_acq_rel;
    static constexpr auto memory_order_seq_cst = std::memory_order_seq_cst;
    
    // ============================================================================
    // Wait/Notify
    // ============================================================================
    
    /**
     * @brief Memory.atomic.wait32
     */
    int32_t atomic_wait32(void* addr, int32_t expected, int64_t timeout_ns);
    
    /**
     * @brief Memory.atomic.wait64
     */
    int32_t atomic_wait64(void* addr, int64_t expected, int64_t timeout_ns);
    
    /**
     * @brief Memory.atomic.notify
     */
    uint32_t atomic_notify(void* addr, uint32_t count);
    
    // ============================================================================
    // Thread-local storage
    // ============================================================================
    
    /**
     * @brief Allocate a TLS key
     */
    uint32_t allocate_tls_key();
    
    /**
     * @brief Free a TLS key
     */
    void free_tls_key(uint32_t key);
    
    /**
     * @brief Get TLS value for current thread
     */
    void* get_tls_value(uint32_t key);
    
    /**
     * @brief Set TLS value for current thread
     */
    void set_tls_value(uint32_t key, void* value);
    
    // ============================================================================
    // Shared memory
    // ============================================================================
    
    /**
     * @brief Register shared memory
     */
    void register_shared_memory(mem_inst_ptr mem);
    
    /**
     * @brief Unregister shared memory
     */
    void unregister_shared_memory(mem_inst_ptr mem);
    
    /**
     * @brief Get shared memory for a region
     */
    mem_inst_ptr get_shared_memory(void* addr);
    
    // ============================================================================
    // Suspend/Resume (for JSPI)
    // ============================================================================
    
    /**
     * @brief Suspend current thread (yield to host)
     */
    void suspend(std::function<void()> resume_callback);
    
    /**
     * @brief Resume a suspended thread
     */
    void resume(thread_id id);
    
    /**
     * @brief Check if thread is suspended
     */
    bool is_suspended(thread_id id) const;
    
    // ============================================================================
    // Statistics
    // ============================================================================
    
    struct stats {
        uint64_t threads_created = 0;
        uint64_t threads_terminated = 0;
        uint64_t threads_active = 0;
        uint64_t context_switches = 0;
        uint64_t atomic_operations = 0;
        uint64_t wait_operations = 0;
        uint64_t notify_operations = 0;
    };
    
    stats get_stats() const;
    void reset_stats();
    
private:
    config config_;
    std::atomic<thread_id> next_thread_id_{MAIN_THREAD_ID + 1};
    
    std::unordered_map<thread_id, std::unique_ptr<thread_control_block>> threads_;
    mutable std::shared_mutex threads_mutex_;
    
    std::atomic<bool> shutting_down_{false};
    
    // TLS
    std::vector<std::pair<std::mutex, std::unordered_map<thread_id, void*>>> tls_slots_;
    std::atomic<uint32_t> next_tls_key_{1};
    mutable std::mutex tls_mutex_;
    
    // Wait queues
    struct wait_entry {
        thread_id id;
        void* address;
        std::function<bool()> predicate;
    };
    
    std::unordered_map<void*, std::vector<wait_entry>> wait_queues_;
    mutable std::mutex wait_mutex_;
    
    // Shared memory tracking
    std::vector<std::pair<void*, mem_inst_ptr>> shared_memory_regions_;
    mutable std::mutex shared_memory_mutex_;
    
    thread_control_block* get_thread(thread_id id);
    const thread_control_block* get_thread(thread_id id) const;
    
    void cleanup_terminated_threads();
    thread_id generate_thread_id();
};

/**
 * @brief Lock guard for mutex
 */
template<typename Mutex>
class lock_guard {
public:
    explicit lock_guard(Mutex& m) : lock_(m) {}
    ~lock_guard() = default;
    
    lock_guard(const lock_guard&) = delete;
    lock_guard& operator=(const lock_guard&) = delete;
    
private:
    std::unique_lock<Mutex> lock_;
};

/**
 * @brief Read lock guard for shared mutex
 */
using read_lock_guard = lock_guard<std::shared_mutex>;

/**
 * @brief Write lock guard for shared mutex
 */
using write_lock_guard = std::unique_lock<std::shared_mutex>;

/**
 * @brief Scoped thread priority
 */
class thread_priority_guard {
public:
    explicit thread_priority_guard(int priority);
    ~thread_priority_guard();
    
private:
    int previous_priority_;
};

} // namespace nexuscore::threading
