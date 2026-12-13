#include "core/games/games_ops.h"

#include "core/memory/memory_common.h"

#include <algorithm>
#include <cmath>

namespace ideam::core::games {

void evaluate_stick_deadzone_2d(
    float p_raw_x,
    float p_raw_y,
    float p_inner_deadzone,
    float p_outer_deadzone,
    int32_t p_curve_mode,
    float p_response_exponent,
    float &r_out_x,
    float &r_out_y
) noexcept {
    const float inner = std::clamp(p_inner_deadzone, 0.0f, 0.95f);
    const float outer = std::clamp(p_outer_deadzone, inner + 0.01f, 1.0f);
    const float span  = std::max(1e-5f, outer - inner);

    if (p_curve_mode == 1) {
        auto shape_axis = [&](float v) noexcept -> float {
            const float av = std::abs(v);
            if (av <= inner) {
                return 0.0f;
            }
            const float norm = std::clamp((av - inner) / span, 0.0f, 1.0f);
            return (v < 0.0f) ? -norm : norm;
        };
        r_out_x = shape_axis(p_raw_x);
        r_out_y = shape_axis(p_raw_y);
        return;
    }

    const float mag = std::sqrt(p_raw_x * p_raw_x + p_raw_y * p_raw_y);
    if (mag <= inner || mag < 1e-6f) {
        r_out_x = 0.0f;
        r_out_y = 0.0f;
        return;
    }

    float norm = std::clamp((mag - inner) / span, 0.0f, 1.0f);
    if (p_curve_mode == 2) {
        norm = norm * norm * norm;
    } else if (p_response_exponent > 0.0f && std::abs(p_response_exponent - 1.0f) > 1e-4f) {
        norm = std::pow(norm, p_response_exponent);
    }

    const float inv_mag = norm / mag;
    r_out_x = p_raw_x * inv_mag;
    r_out_y = p_raw_y * inv_mag;
}

uint32_t pack_rule_precedence_key(
    bool p_important,
    uint8_t p_cascade_layer,
    int32_t p_priority,
    uint8_t p_specificity,
    bool p_bias_signed_priority
) noexcept {
    const int32_t adj_prio   = p_bias_signed_priority ? (p_priority + 128) : p_priority;
    const uint32_t prio_byte = static_cast<uint32_t>(std::clamp<int32_t>(adj_prio, 0, 255)) & 0xFFu;
    return ((p_important ? 1u : 0u) << 24) |
           (static_cast<uint32_t>(p_cascade_layer) << 16) |
           (prio_byte << 8) |
           static_cast<uint32_t>(p_specificity);
}

int32_t resolve_interaction_tug_of_war_batch(
    const int32_t *p_participant_scores,
    const uint8_t *p_participant_is_instigator,
    int32_t p_count,
    float p_instigator_weight,
    float p_competition_weight,
    int32_t &r_instigator_total,
    int32_t &r_competition_total
) noexcept {
    r_instigator_total  = 0;
    r_competition_total = 0;
    if (!p_participant_scores || !p_participant_is_instigator || p_count <= 0) {
        return 0;
    }

    double inst_sum = 0.0;
    double comp_sum = 0.0;
    for (int32_t i = 0; i < p_count; ++i) {
        const double score = static_cast<double>(p_participant_scores[i]);
        if (p_participant_is_instigator[i] != 0u) {
            inst_sum += score;
        } else {
            comp_sum += score;
        }
    }

    r_instigator_total  = static_cast<int32_t>(std::llround(inst_sum * static_cast<double>(p_instigator_weight)));
    r_competition_total = static_cast<int32_t>(std::llround(comp_sum * static_cast<double>(p_competition_weight)));
    return r_instigator_total - r_competition_total;
}

void propagate_time_scales_batch(
    const uint32_t *p_parent_ids,
    const float *p_local_scales,
    float *p_out_effective_scales,
    int64_t p_count,
    float p_root_scale,
    uint8_t p_max_depth
) noexcept {
    if (!p_local_scales || !p_out_effective_scales || p_count <= 0) {
        return;
    }
    const uint8_t depth_cap = std::clamp<uint8_t>(p_max_depth, 1u, 32u);
    for (int64_t i = 0; i < p_count; ++i) {
        float acc = p_root_scale * p_local_scales[i];
        if (p_parent_ids) {
            uint32_t curr = p_parent_ids[i];
            for (uint8_t hop = 0u; hop < depth_cap && curr != INVALID_ID; ++hop) {
                const int64_t pidx = static_cast<int64_t>(curr);
                if (pidx < 0 || pidx >= p_count || pidx == i) {
                    break;
                }
                acc *= p_local_scales[pidx];
                const uint32_t next = p_parent_ids[pidx];
                if (next == curr) {
                    break;
                }
                curr = next;
            }
        }
        p_out_effective_scales[i] = acc;
    }
}

} // namespace ideam::core::games
