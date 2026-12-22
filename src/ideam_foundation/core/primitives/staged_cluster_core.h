#pragma once

/**
 * @file staged_cluster_core.h
 * @brief Pure C++26 DOD POD descriptor for an ordered causal/temporal phase inside a
 *        `StagedClusterResource` (e.g., `Setup -> Trigger -> Aftermath`).
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/primitives`), zero `godot-cpp` includes.
 * @note Alignment & Layout: `StagedPhasePOD` is `alignas(32)` and exactly 32 bytes.
 * @note Thread-safety: Value POD; safe for concurrent worker reads.
 */

#include <cstdint>
#include <type_traits>

namespace ideam::core::primitives {

inline constexpr uint8_t kStagedPhaseFlagActive       = 1u << 0;
inline constexpr uint8_t kStagedPhaseFlagHidePrevious = 1u << 1;

/**
 * @brief Contiguous POD descriptor for one ordered phase in a staged causal cluster (32 bytes).
 */
struct alignas(32) StagedPhasePOD {
    uint32_t phase_hash           = 0u;   ///< FNV-1a 32-bit hash of the phase name.
    uint32_t socket_tag_hash      = 0u;   ///< FNV-1a 32-bit hash of the target `Socket3D` name.
    uint32_t payload_stable_id_lo = 0u;   ///< Low 32 bits of `IdeamResourceLink::stable_id`.
    uint32_t payload_stable_id_hi = 0u;   ///< High 32 bits of `IdeamResourceLink::stable_id`.
    float    min_duration         = 0.0f; ///< Optional minimum phase hold time in seconds.
    uint16_t order_index          = 0u;   ///< Explicit phase order index.
    uint8_t  hide_previous_phase  = 1u;   ///< Non-zero hides earlier phase sockets when active.
    uint8_t  flags                = kStagedPhaseFlagActive | kStagedPhaseFlagHidePrevious;
    uint8_t  reserved[8]          = {0};  ///< Explicit padding to 32 bytes.
};

static_assert(sizeof(StagedPhasePOD) == 32, "StagedPhasePOD must be exactly 32 bytes.");
static_assert(alignof(StagedPhasePOD) == 32, "StagedPhasePOD must be 32-byte aligned.");
static_assert(std::is_trivially_copyable_v<StagedPhasePOD>, "StagedPhasePOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<StagedPhasePOD>, "StagedPhasePOD must be standard layout.");

} // namespace ideam::core::primitives
