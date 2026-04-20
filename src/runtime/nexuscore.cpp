/**
 * NexusCore - Main Runtime Implementation
 * 
 * High-performance WebAssembly runtime with JIT compilation
 */

#include "nexuscore/nexuscore.hpp"
#include "nexuscore/wasm/binary_parser.hpp"
#include "nexuscore/jit/compiler.hpp"
#include "nexuscore/utils/logger.hpp"
#include <fstream>
#include <filesystem>

namespace nexuscore {

NexusCore::NexusCore() {
    LOG_INFO("Initializing NexusCore WebAssembly Runtime");
    
    // Initialize JIT compiler
    if (jit_enabled_) {
        jit_compiler_ = std::make_unique<jit::compiler>();
        LOG_INFO("JIT compiler initialized");
    }
    
    // Initialize WASI runtime
    if (wasi_enabled_) {
        wasi_runtime_ = std::make_unique<wasi::runtime>();
        LOG_INFO("WASI runtime initialized");
    }
    
    // Initialize garbage collector
    if (gc_enabled_) {
        gc_collector_ = std::make_unique<gc::collector>();
        LOG_INFO("Garbage collector initialized");
    }
    
    // Initialize thread manager
    thread_manager_ = std::make_unique<threading::thread_manager>();
    LOG_INFO("Thread manager initialized");
}

NexusCore::~NexusCore() {
    LOG_INFO("Shutting down NexusCore");
}

std::unique_ptr<module> NexusCore::parse_module(const std::vector<uint8_t>& wasm_binary) {
    wasm::binary_parser parser;
    auto result = parser.parse(wasm_binary);
    
    if (!result) {
        LOG_ERROR("Module parsing failed: " + result.error());
        return nullptr;
    }
    
    // Validate the module
    wasm::validator validator;
    if (!validator.validate(*result)) {
        LOG_ERROR("Module validation failed: " + validator.error_message());
        return nullptr;
    }
    
    LOG_DEBUG("Module parsed and validated successfully");
    return std::move(*result);
}

std::unique_ptr<module> NexusCore::parse_module(const std::string& wasm_path) {
    LOG_DEBUG("Loading WASM file: " + wasm_path);
    
    std::ifstream file(wasm_path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        LOG_ERROR("Failed to open file: " + wasm_path);
        return nullptr;
    }
    
    size_t size = file.tellg();
    file.seekg(0, std::ios::beg);
    
    std::vector<uint8_t> wasm_binary(size);
    if (!file.read(reinterpret_cast<char*>(wasm_binary.data()), size)) {
        LOG_ERROR("Failed to read file: " + wasm_path);
        return nullptr;
    }
    
    return parse_module(wasm_binary);
}

instance_ptr NexusCore::instantiate(module_ptr mod) {
    if (!mod) {
        LOG_ERROR("Cannot instantiate null module");
        return nullptr;
    }
    
    LOG_DEBUG("Instantiating module");
    
    // Create linker
    linker link;
    
    // Set up import resolver for WASI
    if (wasi_enabled_ && wasi_runtime_) {
        link.set_import_resolver([this](
            const std::string& module_name,
            const std::string& field_name,
            const auto& type
        ) -> result {
            // Handle WASI imports
            return result{};
        });
    }
    
    // Instantiate the module
    auto inst_result = link.instantiate(store_, mod);
    if (!inst_result) {
        LOG_ERROR("Module instantiation failed: " + inst_result.error());
        return nullptr;
    }
    
    auto inst = *inst_result;
    
    // Bind WASI if enabled
    if (wasi_enabled_ && wasi_runtime_) {
        wasi_runtime_->bind_to_instance(inst);
    }
    
    // Add to store
    store_.add_module_instance(inst);
    
    LOG_INFO("Module instantiated successfully");
    return inst;
}

instance_ptr NexusCore::instantiate(const std::vector<uint8_t>& wasm_binary) {
    auto mod = parse_module(wasm_binary);
    if (!mod) {
        return nullptr;
    }
    return instantiate(std::move(mod));
}

span<uint8_t> NexusCore::get_memory(instance_ptr inst) {
    if (!inst) return {};
    auto mem = inst->get_mem();
    if (!mem) return {};
    return mem->get_span();
}

void NexusCore::set_memory(instance_ptr inst, span<const uint8_t> data, uint32_t offset) {
    if (!inst) return;
    auto mem = inst->get_mem();
    if (!mem) return;
    
    if (offset + data.size() > mem->size()) {
        LOG_WARN("Memory write exceeds bounds, attempting to grow memory");
        uint32_t needed_pages = (offset + data.size() + 65535) / 65536;
        uint32_t current_pages = static_cast<uint32_t>(mem->size() / 65536);
        if (needed_pages > current_pages) {
            mem->data.resize(needed_pages * 65536, 0);
        }
    }
    
    std::memcpy(mem->data_ptr() + offset, data.data(), data.size());
}

void NexusCore::set_jit_enabled(bool enabled) {
    jit_enabled_ = enabled;
    if (enabled && !jit_compiler_) {
        jit_compiler_ = std::make_unique<jit::compiler>();
    } else if (!enabled) {
        jit_compiler_.reset();
    }
}

void NexusCore::set_gc_enabled(bool enabled) {
    gc_enabled_ = enabled;
    if (enabled && !gc_collector_) {
        gc_collector_ = std::make_unique<gc::collector>();
    } else if (!enabled) {
        gc_collector_.reset();
    }
}

void NexusCore::set_wasi_enabled(bool enabled) {
    wasi_enabled_ = enabled;
    if (enabled && !wasi_runtime_) {
        wasi_runtime_ = std::make_unique<wasi::runtime>();
    } else if (!enabled) {
        wasi_runtime_.reset();
    }
}

void NexusCore::set_max_memory_size(size_t max_size) {
    // Update store configuration
}

void NexusCore::set_optimization_level(int level) {
    if (jit_compiler_) {
        auto config = jit_compiler_->get_config();
        config.jit_optimization_level = level;
        jit_compiler_->set_config(config);
    }
}

NexusCore::statistics NexusCore::get_statistics() const {
    statistics stats = stats_;
    
    if (jit_compiler_) {
        auto jit_stats = jit_compiler_->get_stats();
        stats.functions_compiled = jit_stats.functions_compiled;
        stats.compilation_time_ms = jit_stats.compilation_time_ns / 1e6;
    }
    
    return stats;
}

void NexusCore::reset_statistics() {
    stats_ = statistics{};
    
    if (jit_compiler_) {
        jit_compiler_->reset_stats();
    }
}

// ============================================================================
// Module Loader
// ============================================================================

class module_loader {
public:
    static std::unique_ptr<module> load(const std::string& path) {
        std::vector<uint8_t> binary;
        
        // Check if it's a file path or base64 encoded
        if (std::filesystem::exists(path)) {
            std::ifstream file(path, std::ios::binary);
            binary = std::vector<uint8_t>(
                std::istreambuf_iterator<char>(file),
                std::istreambuf_iterator<char>()
            );
        } else {
            // Try as base64
            binary = decode_base64(path);
        }
        
        NexusCore core;
        return core.parse_module(binary);
    }
    
private:
    static std::vector<uint8_t> decode_base64(const std::string& encoded) {
        // Base64 decoding implementation
        const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::vector<uint8_t> result;
        
        size_t i = 0;
        while (i < encoded.size()) {
            uint32_t chunk = 0;
            int padding = 0;
            
            for (int j = 0; j < 4 && i < encoded.size(); ++j) {
                char c = encoded[i++];
                if (c == '=') {
                    padding++;
                    continue;
                }
                chunk <<= 6;
                const char* pos = std::strchr(table, c);
                if (pos) {
                    chunk |= (pos - table);
                }
            }
            
            result.push_back((chunk >> 16) & 0xFF);
            if (padding < 2) result.push_back((chunk >> 8) & 0xFF);
            if (padding < 1) result.push_back(chunk & 0xFF);
        }
        
        return result;
    }
};

} // namespace nexuscore
