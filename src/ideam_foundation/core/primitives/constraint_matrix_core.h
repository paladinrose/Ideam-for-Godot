#pragma once

/**
 * @file constraint_matrix_core.h
 * @brief Pure C++26 DOD PODs and gate evaluators for N-axis categorical intersection grids
 *        mapping cells to tag admission/rejection masks and bounded parameter envelopes.
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/primitives`), zero `godot-cpp` includes.
 * @note Alignment & Layout: `ParameterEnvelopePOD` is `alignas(16)` (16B) and
 *       `ConstraintCellPOD` is `alignas(64)` (64B), both trivially copyable.
 * @note Thread-safety: All free functions are stateless and reentrant.
 */

#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <type_traits>

namespace ideam::core::primitives {

inline constexpr uint8_t kConstraintCellFlagActive         = 1u << 0;
inline constexpr uint8_t kConstraintCellFlagStrictAdmitted = 1u << 1;

/**
 * @brief Bounded scalar parameter envelope `(min, default, max)` keyed by hashed parameter name.
 * @note Size: 16 bytes (`alignas(16)`), trivially copyable.
 */
struct alignas(16) ParameterEnvelopePOD {
    uint32_t param_hash    = 0u;   ///< FNV-1a 32-bit hash of the parameter name.
    float    min_value     = 0.0f; ///< Inclusive lower bound.
    float    default_value = 0.0f; ///< Default / nominal value inside `[min_value, max_value]`.
    float    max_value     = 1.0f; ///< Inclusive upper bound.
};

static_assert(sizeof(ParameterEnvelopePOD) == 16, "ParameterEnvelopePOD must be exactly 16 bytes.");
static_assert(alignof(ParameterEnvelopePOD) == 16, "ParameterEnvelopePOD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<ParameterEnvelopePOD>, "ParameterEnvelopePOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<ParameterEnvelopePOD>, "ParameterEnvelopePOD must be standard layout.");

/**
 * @brief Single cell in an N-axis categorical constraint matrix storing 64-bit tag gates and
 *        an optional slice offset into a contiguous `ParameterEnvelopePOD` buffer.
 * @note Size: 64 bytes (`alignas(64)`), trivially copyable.
 */
struct alignas(64) ConstraintCellPOD {
    uint64_t required_tag_mask = 0ULL; ///< All set bits must be present on candidate.
    uint64_t admitted_tag_mask = 0ULL; ///< Whitelist mask (if non-zero; strict subset when flag set).
    uint64_t rejected_tag_mask = 0ULL; ///< Blacklist mask (any overlap rejects candidate).
    uint32_t cell_key_hash     = 0u;   ///< FNV-1a 32-bit hash of canonical axis coordinate key.
    uint32_t envelope_offset   = 0u;   ///< Offset into external `ParameterEnvelopePOD` span.
    uint16_t envelope_count    = 0u;   ///< Number of parameter envelopes belonging to this cell.
    uint8_t  flags             = kConstraintCellFlagActive; ///< Bit 0: active, Bit 1: strict subset.
    uint8_t  priority          = 0u;   ///< Optional tie-break priority for overlapping rule lookups.
    uint8_t  reserved[28]      = {0};  ///< Explicit padding to 64 bytes.
};

static_assert(sizeof(ConstraintCellPOD) == 64, "ConstraintCellPOD must be exactly 64 bytes.");
static_assert(alignof(ConstraintCellPOD) == 64, "ConstraintCellPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<ConstraintCellPOD>, "ConstraintCellPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<ConstraintCellPOD>, "ConstraintCellPOD must be standard layout.");

/**
 * @brief Evaluates whether `p_candidate_tags` passes a cell's required, rejected, and admitted masks.
 *
 * Evaluation rules:
 * - Inactive cells always return `true` (unconstrained).
 * - If any bit in `rejected_tag_mask` is present in `p_candidate_tags`, returns `false`.
 * - If any bit in `required_tag_mask` is missing from `p_candidate_tags`, returns `false`.
 * - If `admitted_tag_mask != 0`:
 *   - When `kConstraintCellFlagStrictAdmitted` is set, every bit on `p_candidate_tags` must be inside `admitted_tag_mask`.
 *   - Otherwise, `p_candidate_tags` must overlap `admitted_tag_mask` (if `p_candidate_tags != 0`).
 *
 * @param p_cell Cell rule descriptor.
 * @param p_candidate_tags 64-bit tag bitmask for the candidate entity/asset.
 * @return `true` if admitted, `false` if rejected.
 */
[[nodiscard]] constexpr bool evaluate_tag_gate_bits(
        const ConstraintCellPOD &p_cell,
        uint64_t p_candidate_tags) noexcept {
    if ((p_cell.flags & kConstraintCellFlagActive) == 0u) {
        return true;
    }
    if ((p_candidate_tags & p_cell.rejected_tag_mask) != 0ULL) {
        return false;
    }
    if ((p_candidate_tags & p_cell.required_tag_mask) != p_cell.required_tag_mask) {
        return false;
    }
    if (p_cell.admitted_tag_mask != 0ULL) {
        if ((p_cell.flags & kConstraintCellFlagStrictAdmitted) != 0u) {
            if ((p_candidate_tags & ~p_cell.admitted_tag_mask) != 0ULL) {
                return false;
            }
        } else if (p_candidate_tags != 0ULL && (p_candidate_tags & p_cell.admitted_tag_mask) == 0ULL) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Clamps a scalar value into the envelope bounds (safe even if `min_value > max_value`).
 * @param p_env Envelope definition.
 * @param p_value Raw input value.
 * @return Clamped value in `[min(min_value, max_value), max(min_value, max_value)]`.
 */
[[nodiscard]] inline float clamp_parameter_envelope(
        const ParameterEnvelopePOD &p_env,
        float p_value) noexcept {
    const float lo = std::min(p_env.min_value, p_env.max_value);
    const float hi = std::max(p_env.min_value, p_env.max_value);
    if (!std::isfinite(p_value)) {
        return std::clamp(p_env.default_value, lo, hi);
    }
    return std::clamp(p_value, lo, hi);
}

/**
 * @brief Samples a uniform value from the parameter envelope using `r_rng`.
 * @param p_env Envelope definition.
 * @param r_rng Caller-owned deterministic RNG stream.
 * @return Sampled float within `[lo, hi]`.
 */
[[nodiscard]] inline float sample_parameter_envelope(
        const ParameterEnvelopePOD &p_env,
        SeedStreamPOD &r_rng) noexcept {
    const float lo = std::min(p_env.min_value, p_env.max_value);
    const float hi = std::max(p_env.min_value, p_env.max_value);
    if (hi <= lo) {
        return lo;
    }
    return r_rng.next_float_range(lo, hi);
}

/**
 * @brief Computes a row-major flat cell index for an arbitrary N-axis coordinate tuple.
 * @param p_axis_sizes Extent of each axis.
 * @param p_coords Coordinate index along each axis (must match `p_axis_sizes.size()`).
 * @return Flat zero-based index, or `-1` if dimensions mismatch or any coordinate is out of bounds.
 */
[[nodiscard]] constexpr int64_t compute_nd_flat_index(
        std::span<const uint32_t> p_axis_sizes,
        std::span<const uint32_t> p_coords) noexcept {
    if (p_axis_sizes.empty() || p_axis_sizes.size() != p_coords.size()) {
        return -1;
    }
    int64_t index = 0;
    for (size_t i = 0; i < p_axis_sizes.size(); ++i) {
        if (p_axis_sizes[i] == 0u || p_coords[i] >= p_axis_sizes[i]) {
            return -1;
        }
        index = index * static_cast<int64_t>(p_axis_sizes[i]) + static_cast<int64_t>(p_coords[i]);
    }
    return index;
}

} // namespace ideam::core::primitives
