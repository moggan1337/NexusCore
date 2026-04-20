#pragma once

/**
 * @file wasi.hpp
 * @brief WebAssembly System Interface (WASI) implementation
 */

#include "../types.hpp"
#include "../instance.hpp"
#include <string>
#include <vector>
#include <filesystem>
#include <memory>
#include <functional>

namespace nexuscore::wasi {

// WASI version types
enum class wasi_version {
    snapshot0,
    snapshot_preview1,
    newest
};

// File descriptor types
using fd_t = uint32_t;
using cookie_t = uint64_t;

// Preopen directory type
struct preopened_dir {
    std::string path;
    std::string guest_path;
    int host_fd;
    
    preopened_dir(const std::string& p, const std::string& gp, int fd)
        : path(p), guest_path(gp), host_fd(fd) {}
};

// File stat structure
struct file_stat {
    uint64_t dev;
    uint64_t ino;
    filetype type;
    uint64_t nlink;
    uint64_t size;
    uint64_t atim;
    uint64_t mtim;
    uint64_t ctim;
};

enum class filetype : uint8_t {
    unknown = 0,
    block_device = 1,
    character_device = 2,
    directory = 3,
    regular_file = 4,
    socket_dgram = 5,
    socket_stream = 6,
    symbolic_link = 7,
};

enum class fdflags : uint16_t {
    append = 1,
    dsync = 2,
    nonblock = 4,
    rsync = 8,
    sync = 16,
};

enum class oflags : uint16_t {
    creat = 1,
    directory = 2,
    excl = 4,
    trunc = 8,
};

enum class rights : uint64_t {
    fd_datasync = 1ULL << 0,
    fd_read = 1ULL << 1,
    fd_seek = 1ULL << 2,
    fd_set_size = 1ULL << 3,
    fd_sync = 1ULL << 4,
    fd_tell = 1ULL << 5,
    fd_write = 1ULL << 6,
    fd_advise = 1ULL << 7,
    fd_allocate = 1ULL << 8,
    path_create_directory = 1ULL << 9,
    path_create_file = 1ULL << 10,
    path_link_source = 1ULL << 11,
    path_link_target = 1ULL << 12,
    path_open = 1ULL << 13,
    fd_readdir = 1ULL << 14,
    path_readlink = 1ULL << 15,
    path_rename_source = 1ULL << 16,
    path_rename_target = 1ULL << 17,
    path_filestat_get = 1ULL << 18,
    path_filestat_set_size = 1ULL << 19,
    path_filestat_set_times = 1ULL << 20,
    fd_filestat_get = 1ULL << 21,
    fd_filestat_set_size = 1ULL << 22,
    fd_filestat_set_times = 1ULL << 23,
    path_symlink = 1ULL << 24,
    path_remove_directory = 1ULL << 25,
    path_unlink_file = 1ULL << 26,
    poll_fdreadwrite = 1ULL << 27,
    poll_terminate = 1ULL << 28,
    sock_shutdown = 1ULL << 29,
    sock_accept = 1ULL << 30,
    sock_recv = 1ULL << 31,
    sock_send = 1ULL << 32,
    sock_listen = 1ULL << 33,
    sock_connect = 1ULL << 34,
    sock_bind = 1ULL << 35,
    sock_recv_from = 1ULL << 36,
    sock_send_to = 1ULL << 37,
    sock_get_peer_name = 1ULL << 38,
    sock_get_local_name = 1ULL << 39,
    sock_optional = 1ULL << 40,
    poll_oneoff = 1ULL << 41,
};

constexpr rights operator|(rights a, rights b) {
    return static_cast<rights>(static_cast<uint64_t>(a) | static_cast<uint64_t>(b));
}

constexpr rights operator&(rights a, rights b) {
    return static_cast<rights>(static_cast<uint64_t>(a) & static_cast<uint64_t>(b));
}

constexpr bool has_right(rights all, rights check) {
    return (all & check) == check;
}

// Directory entry
struct dirent {
    uint64_t d_next;
    uint64_t d_ino;
    int64_t d_namlen;
    filetype d_type;
    std::string d_name;
};

// Clock IDs
enum class clockid : uint32_t {
    realtime = 0,
    monotonic = 1,
    process_cputime_id = 2,
    thread_cputime_id = 3,
};

// Subscription types
enum class eventtype : uint8_t {
    timeout = 0,
    fd_read = 1,
    fd_write = 2,
    poll_terminate = 3,
    poll_in = 4,
    poll_out = 5,
};

// Exit codes
enum class exitcode {
    success = 0,
    failure = 1,
    return_code = 2,
};

/**
 * @brief WASI runtime context
 */
class runtime {
public:
    runtime();
    ~runtime();
    
    // ============================================================================
    // Configuration
    // ============================================================================
    
    void set_wasi_version(wasi_version version);
    wasi_version get_wasi_version() const { return version_; }
    
    void set_preopened_dir(const std::string& host_path, const std::string& guest_path);
    void set_stdin(FILE* file);
    void set_stdout(FILE* file);
    void set_stderr(FILE* file);
    
    // ============================================================================
    // Environment
    // ============================================================================
    
    void set_env(const std::string& key, const std::string& value);
    void set_arg(const std::string& arg);
    void clear_env();
    
    const std::vector<std::pair<std::string, std::string>>& get_env() const { return env_; }
    const std::vector<std::string>& get_args() const { return args_; }
    
    // ============================================================================
    // WASI functions (snapshot_preview1)
    // ============================================================================
    
    // Args
    int32_t args_sizes_get(uint32_t argv_ptr, uint32_t argv_buf_ptr);
    int32_t args_get(uint32_t argv_ptr, uint32_t argv_buf_ptr);
    
    // Environment
    int32_t environ_sizes_get(uint32_t environ_count_ptr, uint32_t environ_buf_ptr);
    int32_t environ_get(uint32_t environ_ptr, uint32_t environ_buf_ptr);
    
    // Clock
    int32_t clock_res_get(clockid id, uint32_t resolution_ptr);
    int32_t clock_time_get(clockid id, uint64_t precision, uint32_t time_ptr);
    
    // FD
    int32_t fd_close(fd_t fd);
    int32_t fd_datasync(fd_t fd);
    int32_t fd_fdstat_get(fd_t fd, uint32_t fdstat_ptr);
    int32_t fd_fdstat_set_flags(fd_t fd, fdflags flags);
    int32_t fd_fdstat_set_rights(fd_t fd, rights fs_rights_base, rights fs_rights_inheriting);
    int32_t fd_filestat_get(fd_t fd, uint32_t filestat_ptr);
    int32_t fd_filestat_set_size(fd_t fd, uint64_t size);
    int32_t fd_filestat_set_times(fd_t fd, uint64_t atim, uint64_t mtim, uint32_t fst_flags);
    int32_t fd_read(fd_t fd, uint32_t iovs_ptr, uint32_t iovs_len, uint32_t nread_ptr);
    int32_t fd_pread(fd_t fd, uint32_t iovs_ptr, uint32_t iovs_len, uint64_t offset, uint32_t nread_ptr);
    int32_t fd_write(fd_t fd, uint32_t iovs_ptr, uint32_t iovs_len, uint32_t nwritten_ptr);
    int32_t fd_pwrite(fd_t fd, uint32_t iovs_ptr, uint32_t iovs_len, uint64_t offset, uint32_t nwritten_ptr);
    int32_t fd_prestat_get(fd_t fd, uint32_t prestat_ptr);
    int32_t fd_prestat_dir_name(fd_t fd, uint32_t path_ptr, uint32_t path_len);
    int32_t fd_seek(fd_t fd, int64_t offset, int32_t whence, uint32_t newoffset_ptr);
    int32_t fd_tell(fd_t fd, uint32_t offset_ptr);
    int32_t fd_fdstat_put(fd_t fd, uint32_t fdstat_ptr);
    int32_t fd_sync(fd_t fd);
    int32_t fd_advise(fd_t fd, uint64_t offset, uint64_t len, uint32_t advice);
    int32_t fd_allocate(fd_t fd, uint64_t offset, uint64_t len);
    
    // Path
    int32_t path_create_directory(fd_t fd, uint32_t path_ptr, uint32_t path_len);
    int32_t path_open(fd_t fd, uint32_t dirflags, uint32_t path_ptr, uint32_t path_len,
                     oflags oflags, rights fs_rights_base, rights fs_rights_inheriting,
                     fdflags fs_flags, fd_t result_fd_ptr);
    int32_t path_readlink(fd_t fd, uint32_t path_ptr, uint32_t path_len,
                          uint32_t buf_ptr, uint32_t buf_len, uint32_t buf_used_ptr);
    int32_t path_rename(fd_t fd, uint32_t old_path_ptr, uint32_t old_path_len,
                        fd_t new_fd, uint32_t new_path_ptr, uint32_t new_path_len);
    int32_t path_filestat_get(fd_t fd, uint32_t path_ptr, uint32_t path_len, uint32_t stat_ptr);
    int32_t path_filestat_set_times(fd_t fd, uint32_t path_ptr, uint32_t path_len,
                                     uint64_t atim, uint64_t mtim, uint32_t fst_flags);
    int32_t path_symlink(uint32_t old_path_ptr, uint32_t old_path_len,
                         fd_t fd, uint32_t new_path_ptr, uint32_t new_path_len);
    int32_t path_unlink_file(fd_t fd, uint32_t path_ptr, uint32_t path_len);
    int32_t path_remove_directory(fd_t fd, uint32_t path_ptr, uint32_t path_len);
    int32_t path_link(fd_t src_fd, uint32_t src_path_ptr, uint32_t src_path_len,
                      fd_t dest_fd, uint32_t dest_path_ptr, uint32_t dest_path_len);
    
    // Directory
    int32_t fd_readdir(fd_t fd, uint32_t buf_ptr, uint32_t buf_len, uint64_t cookie, uint32_t buf_used_ptr);
    
    // Poll
    int32_t poll_oneoff(uint32_t subs_ptr, uint32_t subs_len, uint32_t events_ptr, uint32_t events_len, uint32_t nevents_ptr);
    
    // Random
    int32_t random_get(uint32_t buf_ptr, uint32_t buf_len);
    
    // Sockets
    int32_t sock_accept(fd_t fd, fdflags flags, fd_t result_fd_ptr);
    int32_t sock_recv(fd_t fd, uint32_t ri_data_ptr, uint32_t ri_data_len, uint32_t ri_flags, uint32_t ro_datalen_ptr, uint32_t ro_flags_ptr);
    int32_t sock_send(fd_t fd, uint32_t si_data_ptr, uint32_t si_data_len, uint32_t si_flags, uint32_t so_datalen_ptr);
    int32_t sock_shutdown(fd_t fd, uint32_t how);
    int32_t sock_bind(fd_t fd, uint32_t addr_ptr, uint32_t addr_len);
    int32_t sock_connect(fd_t fd, uint32_t addr_ptr, uint32_t addr_len);
    int32_t sock_listen(fd_t fd, int32_t backlog);
    int32_t sock_get_local_addr(fd_t fd, uint32_t addr_ptr, uint32_t addr_len_ptr);
    int32_t sock_get_peer_addr(fd_t fd, uint32_t addr_ptr, uint32_t addr_len_ptr);
    int32_t sock_get_type(fd_t fd, uint32_t type_ptr);
    int32_t sock_get_protocol(fd_t fd, uint32_t protocol_ptr);
    
    // Proc
    int32_t proc_exit(int32_t exit_code);
    int32_t proc_raise(int32_t sig);
    int32_t sched_yield();
    int32_t poll_drop(uint32_t fd);
    
    // Random
    int32_t random_get(uint8_t* buf, size_t len);
    
    // Exit
    void exit(int32_t exit_code);
    
    // ============================================================================
    // Instance integration
    // ============================================================================
    
    /**
     * @brief Bind WASI functions to a module instance
     */
    void bind_to_instance(instance_ptr inst);
    
    /**
     * @brief Get memory for WASI operations
     */
    void set_memory(mem_inst_ptr mem) { memory_ = mem; }
    
    /**
     * @brief Check if WASI is enabled
     */
    bool is_enabled() const { return enabled_; }
    void set_enabled(bool enabled) { enabled_ = enabled; }
    
private:
    wasi_version version_ = wasi_version::snapshot_preview1;
    bool enabled_ = true;
    
    std::vector<std::pair<std::string, std::string>> env_;
    std::vector<std::string> args_;
    std::vector<preopened_dir> preopened_dirs_;
    
    mem_inst_ptr memory_;
    
    FILE* stdin_ = stdin;
    FILE* stdout_ = stdout;
    FILE* stderr_ = stderr;
    
    // File descriptor table
    struct fd_entry {
        int host_fd;
        filetype type;
        rights rights_base;
        rights rights_inheriting;
        fdflags flags;
        uint64_t offset;
        std::string path;
    };
    
    std::vector<fd_entry> fd_table_;
    fd_t next_fd_ = 3; // Start after stdin/stdout/stderr
    
    fd_entry* get_fd_entry(fd_t fd);
    fd_t allocate_fd(int host_fd, filetype type, rights rights_base, 
                     rights rights_inheriting, const std::string& path = "");
    int32_t translate_path(fd_t fd, uint32_t path_ptr, uint32_t path_len, std::string& result);
    
    // Memory helpers
    template<typename T>
    T read_memory(uint32_t ptr) const {
        if (!memory_ || ptr + sizeof(T) > memory_->size()) {
            return T{};
        }
        T value{};
        std::memcpy(&value, memory_->data_ptr() + ptr, sizeof(T));
        return value;
    }
    
    template<typename T>
    void write_memory(uint32_t ptr, T value) {
        if (!memory_ || ptr + sizeof(T) > memory_->size()) {
            return;
        }
        std::memcpy(memory_->data_ptr() + ptr, &value, sizeof(T));
    }
    
    void write_string(uint32_t ptr, const std::string& str);
    std::string read_string(uint32_t ptr, size_t len) const;
};

using runtime_ptr = std::shared_ptr<runtime>;

/**
 * @brief WASI function type for host function binding
 */
using wasi_func = std::function<int32_t(runtime&, instance_ptr)>;

/**
 * @brief WASI function registry
 */
class function_registry {
public:
    void register_function(const std::string& module, const std::string& name, wasi_func func);
    wasi_func get_function(const std::string& module, const std::string& name);
    void bind_to_instance(instance_ptr inst, runtime& wasi);
    
private:
    std::unordered_map<std::pair<std::string, std::string>, wasi_func> functions_;
};

} // namespace nexuscore::wasi
