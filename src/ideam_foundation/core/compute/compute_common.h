#pragma once

/**
 * @file compute_common.h
 * @brief Shared GPU Compute (`RenderingDevice`) alignment, std430/std140, and workgroup dispatch helpers.
 *
 * All helpers are header-only `constexpr` / `inline` so downstream packs (`IdeamImages`,
 * `IdeamVFX`, `IdeamLighting`, `IdeamMesh`, `IdeamWorldgen`) can compute dispatch grids
 * and verify 64-byte CPU / 16-byte GPU `std430` staging alignment with zero DLL-boundary cost.
 *
 * @note Alignment & Layout:
 *       - CPU DOD arena buffers align to 64 bytes (`kCpuCacheLineBytes`).
 *       - GPU `std140` / `std430` vector/push-constant blocks align to 16 bytes (`kGpuStd140Alignment`).
 *       - Vulkan/Godot `RenderingDevice` push-constant payloads are capped at 128 bytes (`kMaxPushConstantBytes`).
 */

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ideam::core::compute {

inline constexpr size_t kCpuCacheLineBytes    = 64;
inline constexpr size_t kGpuStd140Alignment   = 16;
inline constexpr size_t kGpuStd430Alignment   = 16;
inline constexpr size_t kMaxPushConstantBytes = 128;

/**
 * @brief Rounds `p_size` up to the next multiple of `p_alignment` (must be power of two).
 */
[[nodiscard]] constexpr size_t align_up_pow2(size_t p_size, size_t p_alignment) noexcept {
    return (p_size + (p_alignment - 1u)) & ~(p_alignment - 1u);
}

/**
 * @brief Computes the number of GPU workgroups required to cover `p_element_count` invocations.
 * @param p_element_count Total elements to process.
 * @param p_local_size_x Workgroup local size along X (defaults to 64).
 * @return Ceiling division `ceil(p_element_count / p_local_size_x)`, or `0` if `p_element_count == 0`.
 */
[[nodiscard]] constexpr uint32_t dispatch_groups_1d(
        uint32_t p_element_count,
        uint32_t p_local_size_x = 64u) noexcept {
    if (p_element_count == 0u || p_local_size_x == 0u) {
        return 0u;
    }
    return (p_element_count + p_local_size_x - 1u) / p_local_size_x;
}

/**
 * @brief Standard 16-byte `std430`-aligned indirect compute dispatch command (`VkDispatchIndirectCommand` layout).
 */
struct alignas(16) DispatchIndirectCommandPOD {
    uint32_t x         = 0; ///< Workgroup count X.
    uint32_t y         = 1; ///< Workgroup count Y.
    uint32_t z         = 1; ///< Workgroup count Z.
    uint32_t _padding  = 0; ///< Explicit padding to 16 bytes (`std430` / `std140`).
};

static_assert(sizeof(DispatchIndirectCommandPOD) == 16, "DispatchIndirectCommandPOD must be 16 bytes.");
static_assert(alignof(DispatchIndirectCommandPOD) == 16, "DispatchIndirectCommandPOD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<DispatchIndirectCommandPOD>, "DispatchIndirectCommandPOD must be trivially copyable.");

} // namespace ideam::core::compute
