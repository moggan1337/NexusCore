/**
 * @file wasi.cpp
 * @brief WASI runtime implementation
 */

#include "nexuscore/wasi/wasi.hpp"
#include "nexuscore/utils/logger.hpp"
#include <cstring>
#include <chrono>
#include <random>

namespace nexuscore::wasi {

// ============================================================================
// Runtime implementation
// ============================================================================

runtime::runtime() {
    // Initialize with stdin/stdout/stderr
    fd_entry stdin_entry;
    stdin_entry.host_fd = 0;
    stdin_entry.type = filetype::character_device;
    stdin_entry.rights_base = rights::fd_read;
    fd_table_.push_back(stdin_entry);
    
    fd_entry stdout_entry;
    stdout_entry.host_fd = 1;
    stdout_entry.type = filetype::character_device;
    stdout_entry.rights_base = rights::fd_write;
    fd_table_.push_back(stdout_entry);
    
    fd_entry stderr_entry;
    stderr_entry.host_fd = 2;
    stderr_entry.type = filetype::character_device;
    stderr_entry.rights_base = rights::fd_write;
    fd_table_.push_back(stderr_entry);
    
    LOG_DEBUG("WASI runtime initialized");
}

runtime::~runtime() = default;

void runtime::set_wasi_version(wasi_version version) {
    version_ = version;
}

void runtime::set_preopened_dir(const std::string& host_path, const std::string& guest_path) {
    // Open directory on host
    int fd = open(host_path.c_str(), O_RDONLY);
    if (fd >= 0) {
        preopened_dirs_.push_back(preopened_dir(host_path, guest_path, fd));
    }
}

void runtime::set_stdin(FILE* file) {
    stdin_ = file;
}

void runtime::set_stdout(FILE* file) {
    stdout_ = file;
}

void runtime::set_stderr(FILE* file) {
    stderr_ = file;
}

void runtime::set_env(const std::string& key, const std::string& value) {
    env_.emplace_back(key, value);
}

void runtime::set_arg(const std::string& arg) {
    args_.push_back(arg);
}

void runtime::clear_env() {
    env_.clear();
}

// ============================================================================
// Args functions
// ============================================================================

int32_t runtime::args_sizes_get(uint32_t argv_ptr, uint32_t argv_buf_ptr) {
    if (!memory_) return -1;
    
    uint32_t total_size = 0;
    for (const auto& arg : args_) {
        total_size += static_cast<uint32_t>(arg.size()) + 1;
    }
    
    // Write argv count
    write_memory<uint32_t>(argv_ptr, static_cast<uint32_t>(args_.size()));
    
    // Write argv buffer size
    write_memory<uint32_t>(argv_buf_ptr, total_size);
    
    // Write argv pointers
    uint32_t offset = 0;
    for (size_t i = 0; i < args_.size(); ++i) {
        write_memory<uint32_t>(argv_ptr + 4 + i * 8, argv_buf_ptr + offset);
        offset += static_cast<uint32_t>(args_[i].size()) + 1;
    }
    
    // Write argv buffer
    offset = 0;
    for (const auto& arg : args_) {
        write_string(argv_buf_ptr + offset, arg);
        offset += static_cast<uint32_t>(arg.size()) + 1;
    }
    
    return 0;
}

int32_t runtime::args_get(uint32_t argv_ptr, uint32_t argv_buf_ptr) {
    return args_sizes_get(argv_ptr, argv_buf_ptr);
}

// ============================================================================
// Environment functions
// ============================================================================

int32_t runtime::environ_sizes_get(uint32_t environ_count_ptr, uint32_t environ_buf_ptr) {
    if (!memory_) return -1;
    
    uint32_t total_size = 0;
    for (const auto& [key, value] : env_) {
        total_size += static_cast<uint32_t>(key.size()) + 1 + static_cast<uint32_t>(value.size()) + 1;
    }
    
    write_memory<uint32_t>(environ_count_ptr, static_cast<uint32_t>(env_.size()));
    write_memory<uint32_t>(environ_buf_ptr, total_size);
    
    return 0;
}

int32_t runtime::environ_get(uint32_t environ_ptr, uint32_t environ_buf_ptr) {
    return environ_sizes_get(environ_ptr, environ_buf_ptr);
}

// ============================================================================
// Clock functions
// ============================================================================

int32_t runtime::clock_res_get(clockid id, uint32_t resolution_ptr) {
    if (!memory_) return -1;
    
    uint64_t resolution = 0;
    switch (id) {
        case clockid::realtime:
            resolution = 1000000; // 1 microsecond
            break;
        case clockid::monotonic:
            resolution = 1000000; // 1 microsecond
            break;
        case clockid::process_cputime_id:
        case clockid::thread_cputime_id:
            resolution = 1000000; // 1 microsecond
            break;
    }
    
    write_memory<uint64_t>(resolution_ptr, resolution);
    return 0;
}

int32_t runtime::clock_time_get(clockid id, uint64_t precision, uint32_t time_ptr) {
    if (!memory_) return -1;
    
    auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    
    switch (id) {
        case clockid::realtime: {
            auto now_sys = std::chrono::system_clock::now().time_since_epoch().count();
            write_memory<uint64_t>(time_ptr, static_cast<uint64_t>(now_sys));
            break;
        }
        case clockid::monotonic:
            write_memory<uint64_t>(time_ptr, static_cast<uint64_t>(now));
            break;
        default:
            write_memory<uint64_t>(time_ptr, static_cast<uint64_t>(now));
            break;
    }
    
    return 0;
}

// ============================================================================
// FD functions
// ============================================================================

int32_t runtime::fd_close(fd_t fd) {
    if (fd >= fd_table_.size()) return -1;
    
    if (fd > 2) {
        ::close(fd_table_[fd].host_fd);
    }
    
    return 0;
}

int32_t runtime::fd_fdstat_get(fd_t fd, uint32_t fdstat_ptr) {
    if (!memory_ || fd >= fd_table_.size()) return -1;
    
    const auto& entry = fd_table_[fd];
    
    write_memory<uint8_t>(fdstat_ptr, static_cast<uint8_t>(entry.type));
    write_memory<uint16_t>(fdstat_ptr + 2, 0); // fs_flags
    write_memory<uint64_t>(fdstat_ptr + 8, static_cast<uint64_t>(entry.rights_base));
    write_memory<uint64_t>(fdstat_ptr + 16, static_cast<uint64_t>(entry.rights_inheriting));
    
    return 0;
}

int32_t runtime::fd_read(fd_t fd, uint32_t iovs_ptr, uint32_t iovs_len, uint32_t nread_ptr) {
    if (!memory_ || fd >= fd_table_.size()) return -1;
    
    auto& entry = fd_table_[fd];
    FILE* file = (fd == 0) ? stdin_ : nullptr;
    
    if (!file) return -1;
    
    size_t total_read = 0;
    
    for (uint32_t i = 0; i < iovs_len; ++i) {
        uint32_t buf = read_memory<uint32_t>(iovs_ptr + i * 16);
        uint32_t buf_len = read_memory<uint32_t>(iovs_ptr + i * 16 + 8);
        
        std::vector<char> temp(buf_len);
        size_t n = fread(temp.data(), 1, buf_len, file);
        
        if (n > 0) {
            for (size_t j = 0; j < n; ++j) {
                write_memory<uint8_t>(buf + j, static_cast<uint8_t>(temp[j]));
            }
            total_read += n;
        }
    }
    
    write_memory<uint32_t>(nread_ptr, static_cast<uint32_t>(total_read));
    return 0;
}

int32_t runtime::fd_write(fd_t fd, uint32_t iovs_ptr, uint32_t iovs_len, uint32_t nwritten_ptr) {
    if (!memory_ || fd >= fd_table_.size()) return -1;
    
    auto& entry = fd_table_[fd];
    FILE* file = (fd == 1) ? stdout_ : (fd == 2 ? stderr_ : nullptr);
    
    if (!file) return -1;
    
    size_t total_written = 0;
    
    for (uint32_t i = 0; i < iovs_len; ++i) {
        uint32_t buf = read_memory<uint32_t>(iovs_ptr + i * 16);
        uint32_t buf_len = read_memory<uint32_t>(iovs_ptr + i * 16 + 8);
        
        for (uint32_t j = 0; j < buf_len; ++j) {
            uint8_t byte = read_memory<uint8_t>(buf + j);
            fputc(byte, file);
        }
        total_written += buf_len;
    }
    
    fflush(file);
    write_memory<uint32_t>(nwritten_ptr, static_cast<uint32_t>(total_written));
    return 0;
}

int32_t runtime::fd_seek(fd_t fd, int64_t offset, int32_t whence, uint32_t newoffset_ptr) {
    if (fd >= fd_table_.size()) return -1;
    
    auto& entry = fd_table_[fd];
    
    int std_whence;
    switch (whence) {
        case 0: std_whence = SEEK_SET; break;
        case 1: std_whence = SEEK_CUR; break;
        case 2: std_whence = SEEK_END; break;
        default: return -1;
    }
    
    off_t result = lseek(entry.host_fd, offset, std_whence);
    if (result < 0) return -1;
    
    entry.offset = result;
    if (memory_) {
        write_memory<uint64_t>(newoffset_ptr, static_cast<uint64_t>(result));
    }
    
    return 0;
}

int32_t runtime::fd_tell(fd_t fd, uint32_t offset_ptr) {
    if (fd >= fd_table_.size()) return -1;
    
    if (memory_) {
        write_memory<uint64_t>(offset_ptr, fd_table_[fd].offset);
    }
    
    return 0;
}

// ============================================================================
// Path functions
// ============================================================================

int32_t runtime::path_open(fd_t fd, uint32_t dirflags, uint32_t path_ptr, 
                           uint32_t path_len, oflags oflags, 
                           rights fs_rights_base, rights fs_rights_inheriting,
                           fdflags fs_flags, fd_t result_fd_ptr) {
    if (!memory_) return -1;
    
    std::string path = read_string(path_ptr, path_len);
    
    // Check preopened directories
    for (const auto& dir : preopened_dirs_) {
        if (path.substr(0, dir.guest_path.size()) == dir.guest_path) {
            std::string rel_path = path.substr(dir.guest_path.size());
            while (rel_path.size() > 0 && rel_path[0] == '/') {
                rel_path = rel_path.substr(1);
            }
            
            int host_fd = openat(dir.host_fd, rel_path.c_str(), 
                                O_RDONLY | ((oflags & oflags::trunc) ? O_TRUNC : 0));
            
            if (host_fd < 0) return -1;
            
            fd_t new_fd = allocate_fd(host_fd, filetype::regular_file, 
                                     fs_rights_base, fs_rights_inheriting, path);
            
            write_memory<uint32_t>(result_fd_ptr, new_fd);
            return 0;
        }
    }
    
    return -1;
}

// ============================================================================
// Random
// ============================================================================

int32_t runtime::random_get(uint32_t buf_ptr, uint32_t buf_len) {
    if (!memory_) return -1;
    
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 255);
    
    for (uint32_t i = 0; i < buf_len; ++i) {
        write_memory<uint8_t>(buf_ptr + i, static_cast<uint8_t>(dis(gen)));
    }
    
    return 0;
}

// ============================================================================
// Process
// ============================================================================

void runtime::exit(int32_t exit_code) {
    LOG_INFO("WASI exit with code: " + std::to_string(exit_code));
    std::exit(exit_code);
}

int32_t runtime::proc_exit(int32_t exit_code) {
    exit(exit_code);
    return 0; // Never reached
}

// ============================================================================
// Helper functions
// ============================================================================

runtime::fd_entry* runtime::get_fd_entry(fd_t fd) {
    if (fd < fd_table_.size()) {
        return &fd_table_[fd];
    }
    return nullptr;
}

fd_t runtime::allocate_fd(int host_fd, filetype type, rights rights_base,
                          rights rights_inheriting, const std::string& path) {
    fd_entry entry;
    entry.host_fd = host_fd;
    entry.type = type;
    entry.rights_base = rights_base;
    entry.rights_inheriting = rights_inheriting;
    entry.path = path;
    entry.offset = 0;
    
    fd_table_.push_back(entry);
    return static_cast<fd_t>(fd_table_.size() - 1);
}

int32_t runtime::translate_path(fd_t fd, uint32_t path_ptr, uint32_t path_len, std::string& result) {
    if (!memory_) return -1;
    
    result = read_string(path_ptr, path_len);
    return 0;
}

template<typename T>
T runtime::read_memory(uint32_t ptr) const {
    if (!memory_ || ptr + sizeof(T) > memory_->size()) {
        return T{};
    }
    T value{};
    std::memcpy(&value, memory_->data_ptr() + ptr, sizeof(T));
    return value;
}

template<typename T>
void runtime::write_memory(uint32_t ptr, T value) {
    if (!memory_ || ptr + sizeof(T) > memory_->size()) {
        return;
    }
    std::memcpy(memory_->data_ptr() + ptr, &value, sizeof(T));
}

void runtime::write_string(uint32_t ptr, const std::string& str) {
    if (!memory_) return;
    size_t len = std::min(str.size(), memory_->size() - ptr);
    std::memcpy(memory_->data_ptr() + ptr, str.data(), len);
    if (ptr + str.size() < memory_->size()) {
        memory_->data_ptr()[ptr + str.size()] = 0;
    }
}

std::string runtime::read_string(uint32_t ptr, size_t len) const {
    if (!memory_ || ptr + len > memory_->size()) {
        return "";
    }
    return std::string(reinterpret_cast<const char*>(memory_->data_ptr() + ptr), len);
}

void runtime::bind_to_instance(instance_ptr inst) {
    // Bind WASI functions to the instance
}

} // namespace nexuscore::wasi
