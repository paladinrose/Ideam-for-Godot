#pragma once

/**
 * @file perturbation_profile_core.h
 * @brief Pure C++26 DOD PODs and seeded bounded jitter evaluator respecting
 *        `SpatialZonePOD` clearance/exclusion masks.
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/primitives`), zero `godot-cpp` includes.
 * @note Alignment & Layout: `PerturbationProfilePOD` and `PerturbationSamplePOD` are
 *       `alignas(64)` and exactly 64 bytes each, trivially copyable.
 * @note Thread-safety: All free functions are stateless and reentrant.
 */

#include "core/primitives/spatial_zone_core.h"
#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <type_traits>

namespace ideam::core::primitives {

inline constexpr uint8_t kPerturbationFlagActive = 1u << 0;

/**
 * @brief Bounded regularity-breaking jitter profile (64 bytes, `alignas(64)`).
 */
struct alignas(64) PerturbationProfilePOD {
    float    pos_jitter[3]          = {0.0f, 0.0f, 0.0f}; ///< Symmetric max position offset per axis.
    float    clearance_margin       = 0.0f;               ///< Probe margin around perturbed point.
    float    rot_jitter_deg[3]      = {0.0f, 0.0f, 0.0f}; ///< Symmetric max Euler degree offset per axis.
    float    uniform_scale_jitter   = 0.0f;               ///< Symmetric uniform scale delta fraction.
    float    scale_jitter[3]        = {0.0f, 0.0f, 0.0f}; ///< Per-axis scale delta fraction (if non-uniform).
    uint32_t exclusion_channel_mask = kSpatialChannelExclusion; ///< Channels treated as forbidden.
    float    intensity              = 1.0f;               ///< Global multiplier in `[0, +inf)`.
    int32_t  priority               = 0;                  ///< Requester priority passed to zone check.
    uint8_t  max_attempts           = 4u;                 ///< Retry cap before falling back to zero offset.
    uint8_t  uniform_scale_only     = 1u;                 ///< Non-zero uses `uniform_scale_jitter`.
    uint8_t  flags                  = kPerturbationFlagActive;
    uint8_t  reserved[5]            = {0};                ///< Explicit padding to 64 bytes.
};

static_assert(sizeof(PerturbationProfilePOD) == 64, "PerturbationProfilePOD must be exactly 64 bytes.");
static_assert(alignof(PerturbationProfilePOD) == 64, "PerturbationProfilePOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<PerturbationProfilePOD>, "PerturbationProfilePOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<PerturbationProfilePOD>, "PerturbationProfilePOD must be standard layout.");

/**
 * @brief Output delta produced by `evaluate_perturbation()` (64 bytes, `alignas(64)`).
 */
struct alignas(64) PerturbationSamplePOD {
    float    delta_position[3]     = {0.0f, 0.0f, 0.0f};
    float    accepted              = 1.0f; ///< `1.0f` if clear of exclusions, `0.0f` on fallback.
    float    delta_rotation_deg[3] = {0.0f, 0.0f, 0.0f};
    uint32_t attempts_used         = 1u;
    float    scale_multiplier[3]   = {1.0f, 1.0f, 1.0f};
    uint8_t  reserved[20]          = {0}; ///< Explicit padding to 64 bytes.
};

static_assert(sizeof(PerturbationSamplePOD) == 64, "PerturbationSamplePOD must be exactly 64 bytes.");
static_assert(alignof(PerturbationSamplePOD) == 64, "PerturbationSamplePOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<PerturbationSamplePOD>, "PerturbationSamplePOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<PerturbationSamplePOD>, "PerturbationSamplePOD must be standard layout.");

namespace detail {

[[nodiscard]] inline bool _is_position_clear(
        std::span<const SpatialZonePOD> p_zones,
        float px,
        float py,
        float pz,
        float p_margin,
        uint32_t p_mask,
        int32_t p_priority) noexcept {
    if (p_zones.empty() || p_mask == kSpatialChannelNone) {
        return true;
    }
    if (is_point_reserved_in_zones(p_zones, px, py, pz, p_mask, p_priority)) {
        return false;
    }
    if (p_margin > 0.0f) {
        if (is_point_reserved_in_zones(p_zones, px + p_margin, py, pz, p_mask, p_priority) ||
            is_point_reserved_in_zones(p_zones, px - p_margin, py, pz, p_mask, p_priority) ||
            is_point_reserved_in_zones(p_zones, px, py, pz + p_margin, p_mask, p_priority) ||
            is_point_reserved_in_zones(p_zones, px, py, pz - p_margin, p_mask, p_priority)) {
            return false;
        }
    }
    return true;
}

} // namespace detail

/**
 * @brief Samples bounded position, rotation, and scale jitter respecting exclusion zones.
 */
[[nodiscard]] inline PerturbationSamplePOD evaluate_perturbation(
        const PerturbationProfilePOD &p_profile,
        const float p_base_pos[3],
        SeedStreamPOD &r_rng,
        std::span<const SpatialZonePOD> p_exclusion_zones = {}) noexcept {
    PerturbationSamplePOD out;
    if ((p_profile.flags & kPerturbationFlagActive) == 0u || p_profile.intensity <= 0.0f) {
        out.attempts_used = 0u;
        return out;
    }

    const float scale = std::max(0.0f, p_profile.intensity);
    const uint32_t max_tries = std::max<uint32_t>(1u, static_cast<uint32_t>(p_profile.max_attempts));
    const float margin = std::max(0.0f, p_profile.clearance_margin);

    out.accepted = 0.0f;
    for (uint32_t attempt = 0u; attempt < max_tries; ++attempt) {
        const float dx = (p_profile.pos_jitter[0] > 0.0f) ? r_rng.next_float_range(-p_profile.pos_jitter[0], p_profile.pos_jitter[0]) * scale : 0.0f;
        const float dy = (p_profile.pos_jitter[1] > 0.0f) ? r_rng.next_float_range(-p_profile.pos_jitter[1], p_profile.pos_jitter[1]) * scale : 0.0f;
        const float dz = (p_profile.pos_jitter[2] > 0.0f) ? r_rng.next_float_range(-p_profile.pos_jitter[2], p_profile.pos_jitter[2]) * scale : 0.0f;
        out.attempts_used = attempt + 1u;
        if (detail::_is_position_clear(
                    p_exclusion_zones,
                    p_base_pos[0] + dx,
                    p_base_pos[1] + dy,
                    p_base_pos[2] + dz,
                    margin,
                    p_profile.exclusion_channel_mask,
                    p_profile.priority)) {
            out.delta_position[0] = dx;
            out.delta_position[1] = dy;
            out.delta_position[2] = dz;
            out.accepted = 1.0f;
            break;
        }
    }

    for (int i = 0; i < 3; ++i) {
        out.delta_rotation_deg[i] = (p_profile.rot_jitter_deg[i] > 0.0f)
            ? r_rng.next_float_range(-p_profile.rot_jitter_deg[i], p_profile.rot_jitter_deg[i]) * scale
            : 0.0f;
    }

    if (p_profile.uniform_scale_only != 0u) {
        const float us = (p_profile.uniform_scale_jitter > 0.0f)
            ? r_rng.next_float_range(-p_profile.uniform_scale_jitter, p_profile.uniform_scale_jitter) * scale
            : 0.0f;
        const float m = std::max(0.05f, 1.0f + us);
        out.scale_multiplier[0] = m;
        out.scale_multiplier[1] = m;
        out.scale_multiplier[2] = m;
    } else {
        for (int i = 0; i < 3; ++i) {
            const float sj = (p_profile.scale_jitter[i] > 0.0f)
                ? r_rng.next_float_range(-p_profile.scale_jitter[i], p_profile.scale_jitter[i]) * scale
                : 0.0f;
            out.scale_multiplier[i] = std::max(0.05f, 1.0f + sj);
        }
    }

    return out;
}

} // namespace ideam::core::primitives
