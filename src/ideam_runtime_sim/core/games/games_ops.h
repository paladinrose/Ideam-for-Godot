#pragma once

/**
 * @file games_ops.h
 * @brief Coarse `IDEAM_RUNTIME_SIM_API` pure C++26 DOD batch operations for `ideam_runtime_sim/core/games/`.
 *
 * Compiled under `pure_core_env` with zero `godot_cpp` dependencies and zero inner-loop heap allocations.
 */

#include "export.h"

#include <cstdint>

namespace ideam::core::games {

/**
 * @brief Applies radial/axial/cubic deadzone shaping to a 2D analog input vector in place.
 *
 * @param p_raw_x Raw X axis value (typically in `[-1, 1]`).
 * @param p_raw_y Raw Y axis value (typically in `[-1, 1]`).
 * @param p_inner_deadzone Inner deadzone radius `[0, 1)`.
 * @param p_outer_deadzone Outer saturation radius `(p_inner_deadzone, 1]`.
 * @param p_curve_mode `0` = radial scaled, `1` = axial independent, `2` = cubic precision.
 * @param p_response_exponent Power curve exponent applied when `p_curve_mode == 0`.
 * @param r_out_x Output shaped X axis.
 * @param r_out_y Output shaped Y axis.
 */
IDEAM_RUNTIME_SIM_API void evaluate_stick_deadzone_2d(
    float p_raw_x,
    float p_raw_y,
    float p_inner_deadzone,
    float p_outer_deadzone,
    int32_t p_curve_mode,
    float p_response_exponent,
    float &r_out_x,
    float &r_out_y
) noexcept;

/**
 * @brief Packs CSS-like rule precedence into a sortable 32-bit unsigned key.
 *
 * @param p_important Whether the rule has `!important` precedence.
 * @param p_cascade_layer Cascade layer index `[0..255]`.
 * @param p_priority Rule priority `[-128..255]`.
 * @param p_specificity Computed selector specificity `[0..255]`.
 * @param p_bias_signed_priority When `true`, shifts `p_priority` by `+128` before clamping.
 * @return Packed 32-bit key `(important << 24) | (layer << 16) | (prio << 8) | specificity`.
 */
IDEAM_RUNTIME_SIM_API uint32_t pack_rule_precedence_key(
    bool p_important,
    uint8_t p_cascade_layer,
    int32_t p_priority,
    uint8_t p_specificity,
    bool p_bias_signed_priority = false
) noexcept;

/**
 * @brief Computes weighted tug-of-war interaction score differential across contiguous participant arrays.
 *
 * @param p_participant_scores Contiguous participant score array (`>= p_count`).
 * @param p_participant_is_instigator Contiguous flag array (`!= 0` for instigator side, `0` for competition).
 * @param p_count Number of participants.
 * @param p_instigator_weight Multiplier applied to instigator sum.
 * @param p_competition_weight Multiplier applied to competition sum.
 * @param r_instigator_total Total weighted instigator score.
 * @param r_competition_total Total weighted competition score.
 * @return Signed differential `r_instigator_total - r_competition_total`.
 */
IDEAM_RUNTIME_SIM_API int32_t resolve_interaction_tug_of_war_batch(
    const int32_t *p_participant_scores,
    const uint8_t *p_participant_is_instigator,
    int32_t p_count,
    float p_instigator_weight,
    float p_competition_weight,
    int32_t &r_instigator_total,
    int32_t &r_competition_total
) noexcept;

/**
 * @brief Propagates hierarchical effective time scales from root/parent rows across `p_count` entity slots.
 *
 * @param p_parent_ids Contiguous parent slot array (`INVALID_ID` for root).
 * @param p_local_scales Contiguous local time scale array.
 * @param p_out_effective_scales Output effective time scale array (`>= p_count`).
 * @param p_count Number of entity slots.
 * @param p_root_scale Global root game time scale.
 * @param p_max_depth Maximum ancestor traversal hops `[1..32]`.
 */
IDEAM_RUNTIME_SIM_API void propagate_time_scales_batch(
    const uint32_t *p_parent_ids,
    const float *p_local_scales,
    float *p_out_effective_scales,
    int64_t p_count,
    float p_root_scale,
    uint8_t p_max_depth = 8u
) noexcept;

} // namespace ideam::core::games
