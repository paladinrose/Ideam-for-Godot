#pragma once

/**
 * @file spatial_stratification_core.h
 * @brief Pure C++26 DOD PODs and band evaluators for arbitrary N-band spatial stratification
 *        along `X`, `Y`, `Z`, `Radial`, or normalized `PathT` axes with scale compression curves.
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/primitives`), zero `godot-cpp` includes.
 * @note Alignment & Layout: `StratificationBandPOD` is `alignas(32)` and exactly 32 bytes.
 * @note Thread-safety: All free functions are stateless and reentrant.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <type_traits>

namespace ideam::core::primitives {

/**
 * @brief Coordinate axis along which stratification bands are evaluated.
 */
enum class StratificationAxis : uint8_t {
    AXIS_X      = 0u, ///< Relative world X distance from origin.
    AXIS_Y      = 1u, ///< Relative world Y height from origin (vertical stories / forced perspective).
    AXIS_Z      = 2u, ///< Relative world Z distance from origin.
    AXIS_RADIAL = 3u, ///< Euclidean distance from origin (macro/meso/micro readability rings).
    AXIS_PATH_T = 4u  ///< Explicit normalized path parameter `t`.
};

inline constexpr uint8_t kStratificationBandFlagActive = 1u << 0;

/**
 * @brief Contiguous POD descriptor for one stratification band (32 bytes, `alignas(32)`).
 */
struct alignas(32) StratificationBandPOD {
    uint32_t role_hash    = 0u;   ///< FNV-1a 32-bit hash of the semantic role name.
    float    range_min    = 0.0f; ///< Inclusive lower coordinate bound.
    float    range_max    = 1.0f; ///< Upper coordinate bound.
    float    scale_start  = 1.0f; ///< Scale multiplier at `range_min`.
    float    scale_end    = 1.0f; ///< Scale multiplier at `range_max`.
    float    detail_share = 0.0f; ///< Normalized detail share from optional `BudgetDistributionResource`.
    uint8_t  focus_tier   = 0u;   ///< `FocusTier` cast to `uint8_t`.
    uint8_t  flags        = kStratificationBandFlagActive;
    uint8_t  reserved[6]  = {0};  ///< Explicit padding to 32 bytes.
};

static_assert(sizeof(StratificationBandPOD) == 32, "StratificationBandPOD must be exactly 32 bytes.");
static_assert(alignof(StratificationBandPOD) == 32, "StratificationBandPOD must be 32-byte aligned.");
static_assert(std::is_trivially_copyable_v<StratificationBandPOD>, "StratificationBandPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<StratificationBandPOD>, "StratificationBandPOD must be standard layout.");

/**
 * @brief Extracts the scalar axis coordinate for `p_pos` relative to `p_origin`.
 */
[[nodiscard]] inline float extract_stratification_coord(
        StratificationAxis p_axis,
        const float p_pos[3],
        const float p_origin[3],
        float p_path_t = 0.0f) noexcept {
    switch (p_axis) {
        case StratificationAxis::AXIS_X:
            return p_pos[0] - p_origin[0];
        case StratificationAxis::AXIS_Y:
            return p_pos[1] - p_origin[1];
        case StratificationAxis::AXIS_Z:
            return p_pos[2] - p_origin[2];
        case StratificationAxis::AXIS_RADIAL: {
            const float dx = p_pos[0] - p_origin[0];
            const float dy = p_pos[1] - p_origin[1];
            const float dz = p_pos[2] - p_origin[2];
            return std::sqrt(dx * dx + dy * dy + dz * dz);
        }
        case StratificationAxis::AXIS_PATH_T:
            return p_path_t;
    }
    return 0.0f;
}

/**
 * @brief Returns the active band index containing `p_coord`, or `-1` if none match.
 */
[[nodiscard]] inline int32_t find_stratification_band_index(
        std::span<const StratificationBandPOD> p_bands,
        float p_coord) noexcept {
    for (size_t i = 0; i < p_bands.size(); ++i) {
        const StratificationBandPOD &b = p_bands[i];
        if ((b.flags & kStratificationBandFlagActive) == 0u) {
            continue;
        }
        const float lo = std::min(b.range_min, b.range_max);
        const float hi = std::max(b.range_min, b.range_max);
        if (p_coord >= lo && p_coord <= hi) {
            return static_cast<int32_t>(i);
        }
    }
    return -1;
}

/**
 * @brief Evaluates the linearly interpolated scale compression multiplier at `p_coord`.
 * @return Scale factor inside the matching band, or `1.0f` if no band matches.
 */
[[nodiscard]] inline float evaluate_stratification_scale(
        std::span<const StratificationBandPOD> p_bands,
        float p_coord) noexcept {
    const int32_t idx = find_stratification_band_index(p_bands, p_coord);
    if (idx < 0) {
        return 1.0f;
    }
    const StratificationBandPOD &b = p_bands[static_cast<size_t>(idx)];
    const float span = b.range_max - b.range_min;
    if (std::abs(span) <= 1e-6f) {
        return b.scale_start;
    }
    const float t = std::clamp((p_coord - b.range_min) / span, 0.0f, 1.0f);
    return b.scale_start + (b.scale_end - b.scale_start) * t;
}

} // namespace ideam::core::primitives
