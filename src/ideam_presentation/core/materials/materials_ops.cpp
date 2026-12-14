#include "core/materials/materials_ops.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ideam::core::materials {

void step_material_effect_tracks_batch(
    MaterialEffectTrackPOD *p_tracks,
    size_t p_count,
    float p_delta,
    uint32_t *r_completed_count
) noexcept {
    if (r_completed_count) {
        *r_completed_count = 0u;
    }
    if (!p_tracks || p_count == 0u) {
        return;
    }

    const float dt = std::max(0.0f, p_delta);

    for (size_t i = 0u; i < p_count; ++i) {
        MaterialEffectTrackPOD &trk = p_tracks[i];
        if ((trk.flags & material_track_flags::ACTIVE) == 0u ||
            (trk.flags & material_track_flags::TWEENING) == 0u) {
            continue;
        }

        if (trk.duration <= 1e-6f) {
            trk.current_value = trk.target_value;
            trk.elapsed_time  = trk.duration;
            trk.flags        &= ~material_track_flags::TWEENING;
            trk.flags        |= material_track_flags::DIRTY;
            trk.priority      = trk.base_priority;
            if (r_completed_count) {
                ++(*r_completed_count);
            }
            continue;
        }

        trk.elapsed_time += dt;
        if (trk.elapsed_time >= trk.duration) {
            if ((trk.flags & material_track_flags::LOOP) != 0u) {
                trk.elapsed_time = std::fmod(trk.elapsed_time, trk.duration);
                if ((trk.flags & material_track_flags::PING_PONG) != 0u) {
                    std::swap(trk.start_value, trk.target_value);
                }
            } else {
                trk.current_value = trk.target_value;
                trk.elapsed_time  = trk.duration;
                trk.flags        &= ~material_track_flags::TWEENING;
                trk.flags        |= material_track_flags::DIRTY;
                trk.priority      = trk.base_priority;
                if (r_completed_count) {
                    ++(*r_completed_count);
                }
                continue;
            }
        }

        const float t_norm = std::clamp(trk.elapsed_time / trk.duration, 0.0f, 1.0f);
        const float eased  = evaluate_track_ease(t_norm, trk.ease_mode);
        const float next_v = trk.start_value + (trk.target_value - trk.start_value) * eased;
        if (std::fabs(next_v - trk.current_value) > 1e-6f) {
            trk.current_value = next_v;
            trk.flags |= material_track_flags::DIRTY;
        }
    }
}

void resolve_material_channels_batch(
    const MaterialEffectSamplePOD *p_samples,
    size_t p_sample_count,
    MaterialResolvedChannelPOD *p_channels,
    size_t p_channel_count,
    float p_epsilon
) noexcept {
    if (!p_channels || p_channel_count == 0u) {
        return;
    }

    const float eps2 = std::max(0.0f, p_epsilon) * std::max(0.0f, p_epsilon);

    for (size_t c = 0u; c < p_channel_count; ++c) {
        MaterialResolvedChannelPOD &ch = p_channels[c];

        const float prev_float = ch.resolved_float;
        const float prev_rgba[4] = {
            ch.resolved_rgba[0], ch.resolved_rgba[1], ch.resolved_rgba[2], ch.resolved_rgba[3]
        };
        const uint8_t prev_bool  = ch.resolved_bool;
        const uint32_t prev_tex  = ch.resolved_texture_index;

        int32_t best_prio        = std::numeric_limits<int32_t>::min();
        uint16_t contrib         = 0u;
        float float_sum          = 0.0f;
        float color_sum[4]       = {0.0f, 0.0f, 0.0f, 0.0f};
        double weight_sum        = 0.0;
        float best_float         = ch.base_float;
        float best_rgba[4]       = {ch.base_rgba[0], ch.base_rgba[1], ch.base_rgba[2], ch.base_rgba[3]};
        uint8_t best_bool        = ch.base_bool;
        uint32_t best_tex        = 0u;

        if (p_samples && p_sample_count > 0u) {
            for (size_t s = 0u; s < p_sample_count; ++s) {
                const MaterialEffectSamplePOD &smp = p_samples[s];
                if (smp.active == 0u || smp.channel_hash != ch.channel_hash || smp.value_kind != ch.value_kind) {
                    continue;
                }

                ++contrib;
                if (smp.priority >= best_prio) {
                    best_prio = smp.priority;
                    best_float = smp.float_value;
                    for (int k = 0; k < 4; ++k) {
                        best_rgba[k] = smp.color_rgba[k];
                    }
                    best_bool = smp.bool_value;
                    best_tex  = smp.texture_index;
                }

                const float w = (ch.blend_mode == MaterialBlendMode::PRIORITY_AVERAGE)
                    ? std::max(1.0f, static_cast<float>(smp.priority))
                    : 1.0f;

                float_sum += smp.float_value * w;
                for (int k = 0; k < 4; ++k) {
                    color_sum[k] += smp.color_rgba[k] * w;
                }
                weight_sum += static_cast<double>(w);
            }
        }

        ch.contributor_count = contrib;
        ch.has_override      = (contrib > 0u) ? 1u : 0u;
        ch.winning_priority  = (contrib > 0u) ? best_prio : 0;

        if (contrib == 0u) {
            ch.resolved_float         = ch.base_float;
            ch.resolved_bool          = ch.base_bool;
            ch.resolved_texture_index = 0u;
            for (int k = 0; k < 4; ++k) {
                ch.resolved_rgba[k] = ch.base_rgba[k];
            }
        } else {
            switch (ch.value_kind) {
                case MaterialChannelValueKind::FLOAT: {
                    if (ch.blend_mode == MaterialBlendMode::PRIORITY) {
                        ch.resolved_float = best_float;
                    } else if (ch.blend_mode == MaterialBlendMode::ADD) {
                        ch.resolved_float = float_sum;
                    } else {
                        ch.resolved_float = (weight_sum > 1e-8)
                            ? static_cast<float>(static_cast<double>(float_sum) / weight_sum)
                            : best_float;
                    }
                    break;
                }
                case MaterialChannelValueKind::COLOR: {
                    if (ch.blend_mode == MaterialBlendMode::PRIORITY) {
                        for (int k = 0; k < 4; ++k) {
                            ch.resolved_rgba[k] = best_rgba[k];
                        }
                    } else if (ch.blend_mode == MaterialBlendMode::ADD) {
                        for (int k = 0; k < 4; ++k) {
                            ch.resolved_rgba[k] = color_sum[k];
                        }
                    } else {
                        const double inv_w = (weight_sum > 1e-8) ? (1.0 / weight_sum) : 1.0;
                        for (int k = 0; k < 4; ++k) {
                            ch.resolved_rgba[k] = static_cast<float>(static_cast<double>(color_sum[k]) * inv_w);
                        }
                    }
                    break;
                }
                case MaterialChannelValueKind::BOOL:
                    ch.resolved_bool = best_bool;
                    break;
                case MaterialChannelValueKind::TEXTURE:
                    ch.resolved_texture_index = best_tex;
                    break;
                default:
                    break;
            }
        }

        uint8_t is_dirty = 0u;
        switch (ch.value_kind) {
            case MaterialChannelValueKind::FLOAT: {
                const float df = ch.resolved_float - prev_float;
                is_dirty = ((df * df) > eps2) ? 1u : 0u;
                break;
            }
            case MaterialChannelValueKind::COLOR: {
                float diff2 = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    const float d = ch.resolved_rgba[k] - prev_rgba[k];
                    diff2 += d * d;
                }
                is_dirty = (diff2 > eps2) ? 1u : 0u;
                break;
            }
            case MaterialChannelValueKind::BOOL:
                is_dirty = (ch.resolved_bool != prev_bool) ? 1u : 0u;
                break;
            case MaterialChannelValueKind::TEXTURE:
                is_dirty = (ch.resolved_texture_index != prev_tex) ? 1u : 0u;
                break;
            default:
                break;
        }
        ch.dirty = is_dirty;
    }
}

void compute_material_variant_buckets_batch(
    MaterialVariantKeyPOD *p_keys,
    size_t p_count,
    int32_t p_num_buckets,
    bool p_fold_lod,
    bool p_fold_group_mask
) noexcept {
    if (!p_keys || p_count == 0u) {
        return;
    }

    for (size_t i = 0u; i < p_count; ++i) {
        MaterialVariantKeyPOD &k = p_keys[i];
        const uint32_t g_mask    = p_fold_group_mask ? (k.group_mask | (k.shader_permutation_mask & 0xFFu)) : 0u;
        const uint8_t lod        = p_fold_lod ? k.lod_level : 0u;
        const int64_t computed   = compute_variant_sort_key(k.material_id, g_mask, lod, p_num_buckets);
        k.sort_key               = static_cast<uint64_t>(computed);
        k.bucket_id              = static_cast<int32_t>(computed);
    }
}

} // namespace ideam::core::materials
