#include "core/memory/hardware_memory_profile.h"

#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/rendering_device.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <new>
#include <thread>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
#elif defined(__APPLE__)
    #include <mach/mach.h>
    #include <sys/sysctl.h>
#elif defined(__linux__)
    #include <sys/sysinfo.h>
    #include <unistd.h>
#endif

namespace ideam::core {

namespace {

[[nodiscard]] constexpr uint64_t align_up_64(uint64_t p_value) noexcept {
    return (p_value + 63ULL) & ~63ULL;
}

void query_os_memory(uint64_t &r_total_bytes, uint64_t &r_avail_bytes) noexcept {
    r_total_bytes = 0;
    r_avail_bytes = 0;

#if defined(_WIN32)
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status)) {
        r_total_bytes = static_cast<uint64_t>(status.ullTotalPhys);
        r_avail_bytes = static_cast<uint64_t>(status.ullAvailPhys);
    }
#elif defined(__linux__)
    struct sysinfo info{};
    if (sysinfo(&info) == 0) {
        const uint64_t unit = static_cast<uint64_t>(info.mem_unit);
        r_total_bytes       = static_cast<uint64_t>(info.totalram) * unit;
        r_avail_bytes       = static_cast<uint64_t>(info.freeram + info.bufferram) * unit;
    }
#elif defined(__APPLE__)
    uint64_t mem_size = 0;
    size_t len        = sizeof(mem_size);
    if (sysctlbyname("hw.memsize", &mem_size, &len, nullptr, 0) == 0) {
        r_total_bytes = mem_size;
    }
    vm_size_t page_size = 4096;
    host_page_size(mach_host_self(), &page_size);
    vm_statistics64_data_t vm_stat{};
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&vm_stat), &count) == KERN_SUCCESS) {
        r_avail_bytes = static_cast<uint64_t>(vm_stat.free_count + vm_stat.inactive_count) * static_cast<uint64_t>(page_size);
    }
#endif

    // Cross-platform Godot OS fallback if native OS query failed or was partial
    if (r_total_bytes == 0 || r_avail_bytes == 0) {
        if (godot::OS *os = godot::OS::get_singleton()) {
            const godot::Dictionary mem_info = os->get_memory_info();
            if (r_total_bytes == 0) {
                const int64_t physical = static_cast<int64_t>(mem_info.get("physical", 0));
                if (physical > 0) {
                    r_total_bytes = static_cast<uint64_t>(physical);
                }
            }
            if (r_avail_bytes == 0) {
                const int64_t free_mem = static_cast<int64_t>(mem_info.get("free", 0));
                if (free_mem > 0) {
                    r_avail_bytes = static_cast<uint64_t>(free_mem);
                }
            }
        }
    }

    // Safe fallback if OS query failed
    if (r_total_bytes == 0) {
        r_total_bytes = 4ULL * 1024ULL * 1024ULL * 1024ULL;
    }
    if (r_avail_bytes == 0) {
        r_avail_bytes = r_total_bytes / 2ULL;
    }
}

} // namespace

HardwareMemoryProfilePOD query_host_hardware_profile(
        const HardwareArenaOverrides &p_overrides,
        godot::RenderingDevice *p_rd) {
    HardwareMemoryProfilePOD profile{};

    query_os_memory(profile.total_physical_ram_bytes, profile.available_physical_ram_bytes);

    const unsigned int hw_threads = std::thread::hardware_concurrency();
    profile.logical_cpu_cores     = (hw_threads > 0u) ? static_cast<uint32_t>(hw_threads) : 1u;

#if defined(__cpp_lib_hardware_interference_size)
    profile.cache_line_bytes = static_cast<uint32_t>(std::hardware_destructive_interference_size);
#else
    profile.cache_line_bytes = 64u;
#endif
    if (profile.cache_line_bytes < 64u) {
        profile.cache_line_bytes = 64u;
    }

    if (p_rd != nullptr) {
        const int64_t max_ssbo = p_rd->limit_get(godot::RenderingDevice::LIMIT_MAX_UNIFORM_BUFFER_SIZE);
        if (max_ssbo > 0) {
            profile.gpu_max_storage_buffer_bytes = static_cast<uint64_t>(max_ssbo);
        }
    }

    profile.low_memory_mode = p_overrides.low_memory_mode ? 1u : 0u;

    // --- Compute Master Block Budget ---
    uint64_t master_bytes = 0;
    if (p_overrides.master_bytes_override > 0) {
        master_bytes = static_cast<uint64_t>(p_overrides.master_bytes_override);
    } else {
        const float clamped_frac = std::clamp(p_overrides.available_ram_fraction, 0.01f, 0.50f);
        master_bytes             = static_cast<uint64_t>(
                static_cast<double>(profile.available_physical_ram_bytes) * static_cast<double>(clamped_frac));

        uint64_t max_cap = static_cast<uint64_t>(p_overrides.max_master_bytes);
        if (p_overrides.low_memory_mode) {
            master_bytes /= 2ULL;
            max_cap = std::min<uint64_t>(max_cap, 128ULL * 1024ULL * 1024ULL);
        }
        const uint64_t min_cap = std::min<uint64_t>(static_cast<uint64_t>(p_overrides.min_master_bytes), max_cap);
        master_bytes           = std::clamp(master_bytes, min_cap, max_cap);
    }
    profile.recommended_master_bytes = align_up_64(master_bytes);

    // --- Compute Transient Arena Budget ---
    uint64_t transient_bytes = 0;
    if (p_overrides.transient_bytes_override > 0) {
        transient_bytes = static_cast<uint64_t>(p_overrides.transient_bytes_override);
    } else {
        const float clamped_ratio = std::clamp(p_overrides.transient_ratio, 0.02f, 0.50f);
        transient_bytes           = static_cast<uint64_t>(
                static_cast<double>(profile.recommended_master_bytes) * static_cast<double>(clamped_ratio));
        if (p_overrides.low_memory_mode) {
            transient_bytes /= 2ULL;
        }
        const uint64_t max_t = static_cast<uint64_t>(p_overrides.max_transient_bytes);
        const uint64_t min_t = std::min<uint64_t>(static_cast<uint64_t>(p_overrides.min_transient_bytes), max_t);
        transient_bytes      = std::clamp(transient_bytes, min_t, max_t);
    }
    profile.recommended_transient_bytes = align_up_64(transient_bytes);

    return profile;
}

} // namespace ideam::core
