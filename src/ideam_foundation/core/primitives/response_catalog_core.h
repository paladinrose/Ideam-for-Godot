#pragma once

/**
 * @file response_catalog_core.h
 * @brief Pure C++26 DOD PODs and Gaussian dial-vector modulation helpers for reusable
 *        reaction/response catalogs filtered by acknowledgment mode and register.
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/primitives`), zero `godot-cpp` includes.
 * @note Alignment & Layout: `ResponseEntryPOD` is `alignas(64)` and exactly 64 bytes,
 *       trivially copyable for direct storage inside contiguous DOD arrays.
 * @note Thread-safety: All free functions are stateless and reentrant.
 */

#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <type_traits>

namespace ideam::core::primitives {

/**
 * @brief Improv/interaction acknowledgment stance ("Yes, And" vs "No, Because" guardrail).
 */
enum class AcknowledgmentMode : uint8_t {
    NONE       = 0u, ///< Unfiltered or silent acknowledgment.
    YES_AND    = 1u, ///< Amplify or play along with the disruption.
    NO_BECAUSE = 2u, ///< Grounded pushback anchored to character stakes/rules.
    DEFLECT    = 3u  ///< Redirect attention or laugh off the disruption.
};

/**
 * @brief Expressive register tier ranging from grounded realism to cartoon exaggeration.
 */
enum class ResponseRegister : uint8_t {
    GROUNDED   = 0u, ///< Realistic, low-key reaction.
    THEATRICAL = 1u, ///< Stagey, expressive reaction.
    CARTOON    = 2u  ///< Full vaudeville / exaggerated escalation.
};

inline constexpr uint8_t kResponseEntryFlagActive = 1u << 0;

/**
 * @brief Contiguous POD descriptor for a single dial-modulated response entry (64 bytes, `alignas(64)`).
 */
struct alignas(64) ResponseEntryPOD {
    uint32_t response_hash       = 0u;    ///< FNV-1a 32-bit hash of the response ID.
    uint32_t stimulus_hash       = 0u;    ///< FNV-1a 32-bit hash of the stimulus category (`0` = wildcard).
    uint32_t archetype_hash      = 0u;    ///< FNV-1a 32-bit hash of the archetype tag (`0` = wildcard).
    float    base_weight         = 1.0f;  ///< Unmodulated base selection weight.
    float    dial_targets[4]     = {0.5f, 0.5f, 0.5f, 0.5f}; ///< Preferred normalized `[0, 1]` dial values.
    float    dial_gains[4]       = {0.0f, 0.0f, 0.0f, 0.0f}; ///< Gaussian selectivity gains (`0` = insensitive).
    uint8_t  dial_indices[4]     = {0xFFu, 0xFFu, 0xFFu, 0xFFu}; ///< Indices into normalized dial vector (`0xFF` = unused).
    uint8_t  acknowledgment_mode = static_cast<uint8_t>(AcknowledgmentMode::YES_AND); ///< `AcknowledgmentMode`.
    uint8_t  register_level      = static_cast<uint8_t>(ResponseRegister::GROUNDED);  ///< `ResponseRegister`.
    uint8_t  flags               = kResponseEntryFlagActive; ///< Bit 0: active/enabled.
    uint8_t  reserved[9]         = {0};   ///< Explicit padding to 64 bytes.
};

static_assert(sizeof(ResponseEntryPOD) == 64, "ResponseEntryPOD must be exactly 64 bytes.");
static_assert(alignof(ResponseEntryPOD) == 64, "ResponseEntryPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<ResponseEntryPOD>, "ResponseEntryPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<ResponseEntryPOD>, "ResponseEntryPOD must be standard layout.");

/**
 * @brief Computes a response entry's effective selection weight modulated by a normalized dial vector.
 *
 * Applies `exp(-gain * (dial - target)^2)` for each active dial slot (`dial_indices[k] != 0xFF`),
 * scaled by `base_weight * p_category_multiplier`.
 *
 * @param p_entry Response descriptor POD.
 * @param p_normalized_dials Normalized `[0, 1]` dial vector matching `ParametricModifierSchema` order.
 * @param p_category_multiplier Optional multiplier from `BudgetDistributionResource`.
 * @return Non-negative modulated weight (`0.0f` when inactive or zeroed).
 */
[[nodiscard]] inline float compute_response_modulated_weight(
        const ResponseEntryPOD &p_entry,
        std::span<const float> p_normalized_dials,
        float p_category_multiplier = 1.0f) noexcept {
    if ((p_entry.flags & kResponseEntryFlagActive) == 0u) {
        return 0.0f;
    }
    if (!std::isfinite(p_entry.base_weight) || p_entry.base_weight <= 0.0f) {
        return 0.0f;
    }
    if (!std::isfinite(p_category_multiplier) || p_category_multiplier <= 0.0f) {
        return 0.0f;
    }

    float weight = p_entry.base_weight * p_category_multiplier;
    for (size_t k = 0; k < 4; ++k) {
        const uint8_t idx = p_entry.dial_indices[k];
        const float gain = p_entry.dial_gains[k];
        if (idx == 0xFFu || static_cast<size_t>(idx) >= p_normalized_dials.size()) {
            continue;
        }
        if (!std::isfinite(gain) || gain <= 0.0f) {
            continue;
        }
        const float dial_val = std::clamp(p_normalized_dials[idx], 0.0f, 1.0f);
        const float target = std::clamp(p_entry.dial_targets[k], 0.0f, 1.0f);
        const float diff = dial_val - target;
        weight *= std::exp(-gain * diff * diff);
    }
    return std::isfinite(weight) ? std::max(0.0f, weight) : 0.0f;
}

/**
 * @brief Draws a candidate index proportionally to `p_weights` using `r_rng`.
 * @param p_weights Contiguous span of candidate weights (negative/non-finite entries ignored).
 * @param r_rng Caller-owned deterministic RNG stream.
 * @return Selected candidate index in `[0, p_weights.size())`, or `-1` if total weight is zero.
 */
[[nodiscard]] inline int32_t select_weighted_response_index(
        std::span<const float> p_weights,
        SeedStreamPOD &r_rng) noexcept {
    double total = 0.0;
    int32_t last_positive = -1;
    for (size_t i = 0; i < p_weights.size(); ++i) {
        const float w = p_weights[i];
        if (std::isfinite(w) && w > 0.0f) {
            total += static_cast<double>(w);
            last_positive = static_cast<int32_t>(i);
        }
    }
    if (total <= 0.0 || last_positive < 0) {
        return -1;
    }

    const double draw = r_rng.next_unit_double() * total;
    double cumulative = 0.0;
    for (size_t i = 0; i < p_weights.size(); ++i) {
        const float w = p_weights[i];
        if (!std::isfinite(w) || w <= 0.0f) {
            continue;
        }
        cumulative += static_cast<double>(w);
        if (cumulative >= draw) {
            return static_cast<int32_t>(i);
        }
    }
    return last_positive;
}

} // namespace ideam::core::primitives
