#pragma once

/**
 * @file hardware_memory_profile.h
 * @brief Host hardware telemetry and automatic DOD arena budget sizing.
 *
 * Queries host physical RAM, available free RAM, CPU logical core count, cache-line size,
 * and optional Godot `RenderingDevice` storage-buffer limits so `MemoryManagerDOD` can
 * automatically size its Master Block and Transient Arena with clean user overrides.
 *
 * @note Alignment & Layout: `HardwareMemoryProfilePOD` is 64-byte aligned, trivially copyable.
 * @note Thread-safety: `query_host_hardware_profile()` is stateless and thread-safe when
 *       `p_rd == nullptr`; pass `p_rd` only from the thread owning the `RenderingDevice`.
 */

#include "export.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace godot {
class RenderingDevice;
}

namespace ideam::core {

/**
 * @brief User-configurable overrides for hardware-aware arena sizing.
 */
struct HardwareArenaOverrides {
    size_t master_bytes_override    = 0;        ///< Non-zero forces an exact Master Block capacity (bytes).
    size_t transient_bytes_override = 0;        ///< Non-zero forces an exact Transient Arena capacity (bytes).
    size_t min_master_bytes         = 16ULL * 1024ULL * 1024ULL;   ///< Lower clamp (default 16 MiB).
    size_t max_master_bytes         = 1024ULL * 1024ULL * 1024ULL; ///< Upper clamp (default 1 GiB).
    size_t min_transient_bytes      = 2ULL * 1024ULL * 1024ULL;    ///< Lower clamp (default 2 MiB).
    size_t max_transient_bytes      = 64ULL * 1024ULL * 1024ULL;   ///< Upper clamp (default 64 MiB).
    float available_ram_fraction    = 0.10f;    ///< Fraction of free RAM targeted for Master Block (default 10%).
    float transient_ratio           = 0.125f;   ///< Transient Arena size as fraction of Master Block (default 12.5%).
    bool low_memory_mode            = false;    ///< Halves budgets and clamps Master Block to <= 128 MiB (e.g. mobile/VR).
};

/**
 * @brief Snapshot of host hardware capabilities and computed DOD arena budgets (64 bytes, `alignas(64)`).
 */
struct alignas(64) HardwareMemoryProfilePOD {
    uint64_t total_physical_ram_bytes     = 0;  ///< Total installed system RAM in bytes.
    uint64_t available_physical_ram_bytes = 0;  ///< Currently available system RAM in bytes.
    uint64_t recommended_master_bytes     = 0;  ///< Computed 64-byte-aligned Master Block budget.
    uint64_t recommended_transient_bytes  = 0;  ///< Computed 64-byte-aligned Transient Arena budget.
    uint64_t gpu_max_storage_buffer_bytes = 0;  ///< RenderingDevice `LIMIT_MAX_STORAGE_BUFFER_RANGE` (0 if unavailable).
    uint32_t logical_cpu_cores            = 1;  ///< Logical hardware threads available for WorkerThreadPool.
    uint32_t cache_line_bytes             = 64; ///< CPU L1 cache-line size in bytes (default 64).
    uint32_t low_memory_mode              = 0;  ///< Non-zero if low-memory clamping was active.
    uint32_t _reserved                    = 0;  ///< Explicit padding to 64-byte cache line.
};

static_assert(sizeof(HardwareMemoryProfilePOD) == 64, "HardwareMemoryProfilePOD must be exactly 64 bytes.");
static_assert(alignof(HardwareMemoryProfilePOD) == 64, "HardwareMemoryProfilePOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<HardwareMemoryProfilePOD>, "HardwareMemoryProfilePOD must be trivially copyable.");

/**
 * @brief Queries host OS memory/CPU capabilities and computes recommended DOD arena budgets.
 * @param p_overrides Optional user overrides and clamp bounds.
 * @param p_rd Optional Godot `RenderingDevice` to query GPU storage buffer limits.
 * @return Populated `HardwareMemoryProfilePOD`.
 */
IDEAM_FOUNDATION_API HardwareMemoryProfilePOD query_host_hardware_profile(
        const HardwareArenaOverrides &p_overrides = {},
        godot::RenderingDevice *p_rd              = nullptr);

} // namespace ideam::core
