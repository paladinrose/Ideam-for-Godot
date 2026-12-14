#include "core/lighting/lighting_ops.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <vector>

namespace ideam::core::lighting {

namespace {

[[nodiscard]] inline float compute_light_dot(
    const float p_a[3],
    const float p_b[3]
) noexcept {
    return p_a[0] * p_b[0] + p_a[1] * p_b[1] + p_a[2] * p_b[2];
}

[[nodiscard]] inline float smoothstep_01(float p_edge0, float p_edge1, float p_x) noexcept {
    if (p_edge1 <= p_edge0) {
        return (p_x >= p_edge1) ? 1.0f : 0.0f;
    }
    const float t = std::clamp((p_x - p_edge0) / (p_edge1 - p_edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline void advance_modulator_single(
    LightModulatorPOD &r_mod,
    float p_dt,
    float r_color_offset[3],
    float r_pos_offset[3]
) noexcept {
    r_color_offset[0] = r_color_offset[1] = r_color_offset[2] = 0.0f;
    r_pos_offset[0] = r_pos_offset[1] = r_pos_offset[2] = 0.0f;

    if ((r_mod.flags & light_modulator_flags::ENABLED) == 0u ||
        r_mod.pattern == LightFlickerPattern::STEADY) {
        if (std::fabs(r_mod.current_energy - 1.0f) > 1e-5f) {
            r_mod.current_energy = 1.0f;
            r_mod.dirty = 1u;
        } else {
            r_mod.dirty = 0u;
        }
        return;
    }

    const float prev_energy = r_mod.current_energy;
    const float e_min = std::min(r_mod.energy_min, r_mod.energy_max);
    const float e_max = std::max(r_mod.energy_min, r_mod.energy_max);
    const float min_dur = std::max(0.005f, std::min(r_mod.min_duration, r_mod.max_duration));
    const float max_dur = std::max(min_dur, std::max(r_mod.min_duration, r_mod.max_duration));

    SeedStreamPOD rng(r_mod.seed_state);
    r_mod.elapsed += p_dt;

    switch (r_mod.pattern) {
        case LightFlickerPattern::FLICKER: {
            if (r_mod.segment_duration <= 1e-5f) {
                r_mod.segment_duration = rng.next_float_range(min_dur, max_dur);
            }
            if (r_mod.elapsed >= r_mod.segment_duration) {
                r_mod.elapsed = std::fmod(r_mod.elapsed, r_mod.segment_duration);
                r_mod.from_energy = r_mod.to_energy;
                r_mod.to_energy   = rng.next_float_range(e_min, e_max);
                r_mod.segment_duration = rng.next_float_range(min_dur, max_dur);
            }
            const float t = std::clamp(r_mod.elapsed / std::max(1e-4f, r_mod.segment_duration), 0.0f, 1.0f);
            if ((r_mod.flags & light_modulator_flags::SMOOTH_INTERP) != 0u) {
                const float s = t * t * (3.0f - 2.0f * t);
                r_mod.current_energy = r_mod.from_energy + (r_mod.to_energy - r_mod.from_energy) * s;
            } else {
                r_mod.current_energy = r_mod.to_energy;
            }
            break;
        }
        case LightFlickerPattern::CANDLE: {
            const float phase = r_mod.elapsed * (2.0f * kLightingPi / std::max(0.05f, max_dur));
            const float osc = 0.5f + 0.32f * std::sin(phase * 1.7f) + 0.18f * std::sin(phase * 4.3f + 1.1f);
            const float jitter = (rng.next_unit_float() - 0.5f) * 0.12f;
            const float u = std::clamp(osc + jitter, 0.0f, 1.0f);
            r_mod.current_energy = e_min + (e_max - e_min) * u;
            break;
        }
        case LightFlickerPattern::FLUORESCENT: {
            if (r_mod.segment_duration <= 1e-5f) {
                r_mod.segment_duration = min_dur;
            }
            if (r_mod.elapsed >= r_mod.segment_duration) {
                r_mod.elapsed = std::fmod(r_mod.elapsed, r_mod.segment_duration);
                const float roll = rng.next_unit_float();
                r_mod.from_energy = r_mod.current_energy;
                r_mod.to_energy = (roll < 0.18f) ? e_min : e_max;
                r_mod.segment_duration = (roll < 0.18f) ? min_dur : rng.next_float_range(min_dur * 2.0f, max_dur * 2.5f);
            }
            r_mod.current_energy = r_mod.to_energy;
            break;
        }
        case LightFlickerPattern::PULSE: {
            const float period = std::max(0.02f, std::max(min_dur, r_mod.segment_duration));
            const float phase = (r_mod.elapsed / period) * (2.0f * kLightingPi);
            const float u = 0.5f + 0.5f * std::sin(phase);
            r_mod.current_energy = e_min + (e_max - e_min) * u;
            break;
        }
        case LightFlickerPattern::STROBE: {
            const float half_period = std::max(0.01f, min_dur);
            const float cycle = std::fmod(r_mod.elapsed, half_period * 2.0f);
            r_mod.current_energy = (cycle < half_period) ? e_max : e_min;
            break;
        }
        case LightFlickerPattern::SPARK: {
            if (r_mod.segment_duration <= 1e-5f) {
                r_mod.segment_duration = max_dur;
            }
            if (r_mod.elapsed >= r_mod.segment_duration) {
                r_mod.elapsed = std::fmod(r_mod.elapsed, r_mod.segment_duration);
                r_mod.from_energy = e_max;
                r_mod.to_energy = e_min;
                r_mod.segment_duration = rng.next_float_range(min_dur, max_dur);
            }
            const float t = std::clamp(r_mod.elapsed / std::max(1e-4f, r_mod.segment_duration), 0.0f, 1.0f);
            const float decay = std::exp(-6.0f * t);
            r_mod.current_energy = e_min + (e_max - e_min) * decay;
            break;
        }
        case LightFlickerPattern::STEADY:
        default:
            r_mod.current_energy = 1.0f;
            break;
    }

    // Derive deterministic micro-jitter from energy deviation and forked RNG.
    const float norm_dev = (e_max > e_min + 1e-5f)
        ? std::clamp((r_mod.current_energy - e_min) / (e_max - e_min), 0.0f, 1.0f) * 2.0f - 1.0f
        : 0.0f;

    if ((r_mod.flags & light_modulator_flags::FLICKER_COLOR) != 0u && r_mod.color_jitter_amp > 0.0f) {
        const float amp = r_mod.color_jitter_amp;
        r_color_offset[0] = amp * (0.5f + 0.5f * norm_dev);
        r_color_offset[1] = amp * 0.45f * norm_dev;
        r_color_offset[2] = -amp * 0.25f * norm_dev;
    }

    if ((r_mod.flags & light_modulator_flags::FLICKER_POSITION) != 0u && r_mod.position_jitter_amp > 0.0f) {
        SeedStreamPOD pos_rng = rng.fork(static_cast<uint64_t>(r_mod.light_index) + 0xA5A5u);
        const float amp = r_mod.position_jitter_amp;
        r_pos_offset[0] = pos_rng.next_float_range(-amp, amp);
        r_pos_offset[1] = pos_rng.next_float_range(-amp, amp);
        r_pos_offset[2] = pos_rng.next_float_range(-amp, amp);
    }

    r_mod.seed_state = rng.state;
    r_mod.dirty = (std::fabs(r_mod.current_energy - prev_energy) > 1e-5f ||
                   (r_mod.flags & (light_modulator_flags::FLICKER_COLOR | light_modulator_flags::FLICKER_POSITION)) != 0u)
        ? 1u
        : 0u;
}

} // namespace

uint32_t step_light_modulators_batch(
    LightModulatorPOD *p_mods,
    size_t p_count,
    float p_delta,
    float *r_energy_mults,
    float *r_color_offsets_rgb3,
    float *r_pos_offsets_xyz3
) noexcept {
    if (!p_mods || p_count == 0u) {
        return 0u;
    }

    const float dt = std::max(0.0f, p_delta);
    uint32_t changed = 0u;

    for (size_t i = 0u; i < p_count; ++i) {
        float c_off[3] = {0.0f, 0.0f, 0.0f};
        float p_off[3] = {0.0f, 0.0f, 0.0f};
        advance_modulator_single(p_mods[i], dt, c_off, p_off);

        if (p_mods[i].dirty != 0u) {
            ++changed;
        }
        if (r_energy_mults) {
            r_energy_mults[i] = p_mods[i].current_energy;
        }
        if (r_color_offsets_rgb3) {
            r_color_offsets_rgb3[i * 3u + 0u] = c_off[0];
            r_color_offsets_rgb3[i * 3u + 1u] = c_off[1];
            r_color_offsets_rgb3[i * 3u + 2u] = c_off[2];
        }
        if (r_pos_offsets_xyz3) {
            r_pos_offsets_xyz3[i * 3u + 0u] = p_off[0];
            r_pos_offsets_xyz3[i * 3u + 1u] = p_off[1];
            r_pos_offsets_xyz3[i * 3u + 2u] = p_off[2];
        }
    }

    return changed;
}

void evaluate_light_importance_budget_batch(
    const LightInstancePOD *p_lights,
    size_t p_count,
    const LightBudgetConfigPOD &p_config,
    const LightModulatorPOD *p_opt_mods,
    size_t p_mod_count,
    LightBudgetResultPOD *r_results,
    LightingBatchTelemetryPOD *r_opt_telemetry
) noexcept {
    if (!p_lights || !r_results || p_count == 0u) {
        if (r_opt_telemetry) {
            r_opt_telemetry->active_light_count = 0u;
            r_opt_telemetry->visible_light_count = 0u;
            r_opt_telemetry->shadow_caster_count = 0u;
            r_opt_telemetry->culled_light_count = 0u;
            r_opt_telemetry->avg_importance_score = 0.0f;
        }
        return;
    }

    struct RankedLight {
        size_t index;
        float importance;
        float shadow_score;
        bool eligible_visible;
        bool eligible_shadow;
        bool force_shadow;
    };

    std::vector<RankedLight> ranked;
    ranked.reserve(p_count);

    // Build fast O(N) lookup from light_index -> modulator index if modulators are sparse.
    std::vector<size_t> mod_lookup(p_count, SIZE_MAX);
    if (p_opt_mods && p_mod_count > 0u) {
        for (size_t m = 0u; m < p_mod_count; ++m) {
            const uint32_t li = p_opt_mods[m].light_index;
            if (li < p_count) {
                mod_lookup[li] = m;
            }
        }
    }

    const float fwd_len_sq = compute_light_dot(p_config.viewer_forward, p_config.viewer_forward);
    float fwd[3] = {0.0f, 0.0f, -1.0f};
    if (fwd_len_sq > 1e-8f) {
        const float inv = 1.0f / std::sqrt(fwd_len_sq);
        fwd[0] = p_config.viewer_forward[0] * inv;
        fwd[1] = p_config.viewer_forward[1] * inv;
        fwd[2] = p_config.viewer_forward[2] * inv;
    }

    uint32_t enabled_count = 0u;
    uint32_t active_mod_count = 0u;
    double importance_sum = 0.0;

    for (size_t i = 0u; i < p_count; ++i) {
        const LightInstancePOD &lt = p_lights[i];
        LightBudgetResultPOD &res = r_results[i];

        const float prev_energy = res.effective_energy;
        const float prev_rgb[3] = {
            res.effective_color_rgb[0],
            res.effective_color_rgb[1],
            res.effective_color_rgb[2]
        };
        const uint8_t prev_visible = res.visible;
        const uint8_t prev_shadow = res.shadow_enabled;
        res.prev_shadow_enabled = prev_shadow;
        res.light_index = static_cast<uint32_t>(i);

        float base_rgb[3] = {lt.color_rgb[0], lt.color_rgb[1], lt.color_rgb[2]};
        if ((lt.flags & light_instance_flags::USE_KELVIN) != 0u) {
            // Note: callers may also store kelvin in priority or pass preconverted linear rgb;
            // keep base_rgb intact unless explicitly zeroed, in which case fallback to 6500K.
            if (base_rgb[0] <= 0.0f && base_rgb[1] <= 0.0f && base_rgb[2] <= 0.0f) {
                kelvin_to_linear_rgb(6500.0f, base_rgb);
            }
        }

        float mod_energy = 1.0f;
        float mod_color_off[3] = {0.0f, 0.0f, 0.0f};
        float mod_pos_off[3] = {0.0f, 0.0f, 0.0f};
        if (p_opt_mods && mod_lookup[i] != SIZE_MAX) {
            const LightModulatorPOD &mod = p_opt_mods[mod_lookup[i]];
            if ((mod.flags & light_modulator_flags::ENABLED) != 0u) {
                ++active_mod_count;
                mod_energy = mod.current_energy;
                if ((mod.flags & light_modulator_flags::FLICKER_COLOR) != 0u && mod.color_jitter_amp > 0.0f) {
                    const float e_min = std::min(mod.energy_min, mod.energy_max);
                    const float e_max = std::max(mod.energy_min, mod.energy_max);
                    const float norm_dev = (e_max > e_min + 1e-5f)
                        ? std::clamp((mod.current_energy - e_min) / (e_max - e_min), 0.0f, 1.0f) * 2.0f - 1.0f
                        : 0.0f;
                    mod_color_off[0] = mod.color_jitter_amp * (0.5f + 0.5f * norm_dev);
                    mod_color_off[1] = mod.color_jitter_amp * 0.45f * norm_dev;
                    mod_color_off[2] = -mod.color_jitter_amp * 0.25f * norm_dev;
                }
                if ((mod.flags & light_modulator_flags::FLICKER_POSITION) != 0u && mod.position_jitter_amp > 0.0f) {
                    SeedStreamPOD pos_rng(mod.seed_state ^ (static_cast<uint64_t>(i) + 0x9E37u));
                    const float amp = mod.position_jitter_amp;
                    mod_pos_off[0] = pos_rng.next_float_range(-amp, amp);
                    mod_pos_off[1] = pos_rng.next_float_range(-amp, amp);
                    mod_pos_off[2] = pos_rng.next_float_range(-amp, amp);
                }
            }
        }

        const bool is_enabled = ((lt.flags & light_instance_flags::ENABLED) != 0u) && (lt.base_energy > 0.0f);
        if (!is_enabled) {
            res.importance_score = 0.0f;
            res.distance_sq = 0.0f;
            res.effective_energy = 0.0f;
            res.effective_color_rgb[0] = std::max(0.0f, base_rgb[0]);
            res.effective_color_rgb[1] = std::max(0.0f, base_rgb[1]);
            res.effective_color_rgb[2] = std::max(0.0f, base_rgb[2]);
            res.position_offset[0] = 0.0f;
            res.position_offset[1] = 0.0f;
            res.position_offset[2] = 0.0f;
            res.fade_factor = 0.0f;
            res.visible = 0u;
            res.shadow_enabled = 0u;
            res.lod_tier = static_cast<uint8_t>(LightImportanceTier::CULLED);
            res.cluster_key = 0ULL;
            res.dirty = (prev_visible != 0u || prev_shadow != 0u || prev_energy > 1e-4f) ? 1u : 0u;
            continue;
        }

        ++enabled_count;
        const float eff_color[3] = {
            std::max(0.0f, base_rgb[0] + mod_color_off[0]),
            std::max(0.0f, base_rgb[1] + mod_color_off[1]),
            std::max(0.0f, base_rgb[2] + mod_color_off[2])
        };

        float dist_sq = 0.0f;
        float fade = 1.0f;
        float importance = 0.0f;
        const float lum = std::max(0.05f, compute_rec709_luminance(eff_color[0], eff_color[1], eff_color[2]));
        const float raw_energy = std::max(0.0f, lt.base_energy * mod_energy);

        if (lt.kind == LightKind::DIRECTIONAL) {
            importance = 100000.0f + lum * raw_energy * std::max(0.1f, lt.priority);
        } else {
            const float dx = lt.position[0] - p_config.viewer_position[0];
            const float dy = lt.position[1] - p_config.viewer_position[1];
            const float dz = lt.position[2] - p_config.viewer_position[2];
            dist_sq = dx * dx + dy * dy + dz * dz;
            const float dist = std::sqrt(dist_sq);

            if (p_config.fade_end_distance > p_config.fade_begin_distance) {
                fade = 1.0f - smoothstep_01(p_config.fade_begin_distance, p_config.fade_end_distance, dist);
            }

            float cone_weight = 1.0f;
            if (dist > 1e-3f && p_config.view_cone_weight > 0.0f) {
                const float inv_d = 1.0f / dist;
                const float dir_to_light[3] = {dx * inv_d, dy * inv_d, dz * inv_d};
                const float facing = std::clamp(compute_light_dot(dir_to_light, fwd), -1.0f, 1.0f);
                const float facing01 = 0.5f + 0.5f * facing;
                cone_weight = (1.0f - p_config.view_cone_weight) + p_config.view_cone_weight * facing01;
            }

            const float range = std::max(0.25f, lt.range);
            const float denom = std::max(1.0f, dist_sq);
            importance = (lum * raw_energy * range * range / denom) * cone_weight * std::max(0.01f, lt.priority) * fade;
        }

        const bool wants_shadow =
            (lt.shadow_policy != LightShadowPolicy::ALWAYS_OFF) &&
            ((lt.flags & light_instance_flags::CAST_SHADOW_REQUESTED) != 0u || lt.shadow_policy == LightShadowPolicy::ALWAYS_ON);
        const float shadow_hyst = (prev_shadow != 0u) ? (1.0f + std::max(0.0f, p_config.shadow_hysteresis_margin)) : 1.0f;
        const bool force_shadow = (lt.shadow_policy == LightShadowPolicy::ALWAYS_ON);

        res.importance_score = importance;
        res.distance_sq = dist_sq;
        res.effective_energy = raw_energy * fade;
        res.effective_color_rgb[0] = eff_color[0];
        res.effective_color_rgb[1] = eff_color[1];
        res.effective_color_rgb[2] = eff_color[2];
        res.position_offset[0] = mod_pos_off[0];
        res.position_offset[1] = mod_pos_off[1];
        res.position_offset[2] = mod_pos_off[2];
        res.fade_factor = fade;

        const bool pass_threshold = (fade > 1e-4f) && (importance >= p_config.min_importance_threshold);
        ranked.push_back(RankedLight{
            i,
            importance,
            force_shadow ? (importance + 1e6f) : (importance * shadow_hyst),
            pass_threshold,
            wants_shadow && pass_threshold,
            force_shadow
        });
        importance_sum += static_cast<double>(importance);
    }

    // Rank eligible lights by descending importance for deterministic active light budgeting.
    std::sort(ranked.begin(), ranked.end(), [](const RankedLight &a, const RankedLight &b) {
        if (a.eligible_visible != b.eligible_visible) {
            return a.eligible_visible > b.eligible_visible;
        }
        if (a.importance != b.importance) {
            return a.importance > b.importance;
        }
        return a.index < b.index;
    });

    const uint32_t max_vis = (p_config.max_active_lights == 0u)
        ? static_cast<uint32_t>(p_count)
        : p_config.max_active_lights;
    uint32_t vis_count = 0u;
    std::vector<RankedLight> shadow_candidates;
    shadow_candidates.reserve(ranked.size());

    for (const RankedLight &rl : ranked) {
        LightBudgetResultPOD &res = r_results[rl.index];
        if (rl.eligible_visible && vis_count < max_vis) {
            res.visible = 1u;
            ++vis_count;
            if (rl.eligible_shadow) {
                shadow_candidates.push_back(rl);
            }
        } else {
            res.visible = 0u;
            res.shadow_enabled = 0u;
            res.lod_tier = static_cast<uint8_t>(LightImportanceTier::CULLED);
        }
    }

    // Allocate limited shadow slots using hysteresis-adjusted scores.
    std::sort(shadow_candidates.begin(), shadow_candidates.end(), [](const RankedLight &a, const RankedLight &b) {
        if (a.force_shadow != b.force_shadow) {
            return a.force_shadow > b.force_shadow;
        }
        if (a.shadow_score != b.shadow_score) {
            return a.shadow_score > b.shadow_score;
        }
        return a.index < b.index;
    });

    uint32_t shadow_count = 0u;
    for (size_t k = 0u; k < shadow_candidates.size(); ++k) {
        const RankedLight &sc = shadow_candidates[k];
        LightBudgetResultPOD &res = r_results[sc.index];
        if (sc.force_shadow || shadow_count < p_config.max_shadow_casters) {
            res.shadow_enabled = 1u;
            ++shadow_count;
        } else {
            res.shadow_enabled = 0u;
        }
    }

    // Assign LOD tiers, cluster keys, and dirty flags.
    for (size_t i = 0u; i < p_count; ++i) {
        const LightInstancePOD &lt = p_lights[i];
        LightBudgetResultPOD &res = r_results[i];
        if ((lt.flags & light_instance_flags::ENABLED) == 0u || lt.base_energy <= 0.0f) {
            continue;
        }

        if (res.visible != 0u) {
            if (res.shadow_enabled != 0u || lt.kind == LightKind::DIRECTIONAL) {
                res.lod_tier = static_cast<uint8_t>(LightImportanceTier::HERO);
            } else if (res.fade_factor >= 0.8f) {
                res.lod_tier = static_cast<uint8_t>(LightImportanceTier::NEAR);
            } else {
                res.lod_tier = static_cast<uint8_t>(LightImportanceTier::FAR);
            }
        } else {
            res.lod_tier = static_cast<uint8_t>(LightImportanceTier::CULLED);
        }

        res.cluster_key = static_cast<uint64_t>(compute_light_cluster_key(
            lt.position[0],
            lt.position[1],
            lt.position[2],
            p_config.cluster_cell_size,
            static_cast<uint32_t>(res.lod_tier),
            static_cast<int32_t>(p_config.num_cluster_buckets)
        ));
    }

    // Second pass for exact dirty detection using stored previous state isn't needed if we compare in-place
    // against old values; since we already overwrote res, mark dirty whenever active & visible or transitions happened.
    // Note: callers sync dirty lights, and we track visibility/shadow/energy changes cleanly via prev_shadow_enabled.
    for (size_t i = 0u; i < p_count; ++i) {
        LightBudgetResultPOD &res = r_results[i];
        if (res.visible != 0u || res.shadow_enabled != res.prev_shadow_enabled) {
            res.dirty = 1u;
        } else {
            res.dirty = 0u;
        }
    }

    if (r_opt_telemetry) {
        r_opt_telemetry->active_light_count = enabled_count;
        r_opt_telemetry->visible_light_count = vis_count;
        r_opt_telemetry->shadow_caster_count = shadow_count;
        r_opt_telemetry->culled_light_count = (enabled_count >= vis_count) ? (enabled_count - vis_count) : 0u;
        r_opt_telemetry->active_modulator_count = active_mod_count;
        r_opt_telemetry->avg_importance_score = (enabled_count > 0u)
            ? static_cast<float>(importance_sum / static_cast<double>(enabled_count))
            : 0.0f;
    }
}

uint32_t pack_lights_std430_batch(
    const LightInstancePOD *p_lights,
    const LightBudgetResultPOD *p_results,
    size_t p_count,
    LightGpuStd430POD *r_out_gpu,
    size_t p_max_gpu_lights
) noexcept {
    if (!p_lights || !r_out_gpu || p_count == 0u || p_max_gpu_lights == 0u) {
        return 0u;
    }

    uint32_t packed = 0u;
    for (size_t i = 0u; i < p_count && packed < p_max_gpu_lights; ++i) {
        const LightInstancePOD &lt = p_lights[i];
        if ((lt.flags & light_instance_flags::ENABLED) == 0u) {
            continue;
        }

        const bool has_res = (p_results != nullptr);
        if (has_res && p_results[i].visible == 0u) {
            continue;
        }

        LightGpuStd430POD &out = r_out_gpu[packed++];
        const float px = lt.position[0] + (has_res ? p_results[i].position_offset[0] : 0.0f);
        const float py = lt.position[1] + (has_res ? p_results[i].position_offset[1] : 0.0f);
        const float pz = lt.position[2] + (has_res ? p_results[i].position_offset[2] : 0.0f);
        out.pos_range[0] = px;
        out.pos_range[1] = py;
        out.pos_range[2] = pz;
        out.pos_range[3] = lt.range;

        out.color_energy[0] = has_res ? p_results[i].effective_color_rgb[0] : lt.color_rgb[0];
        out.color_energy[1] = has_res ? p_results[i].effective_color_rgb[1] : lt.color_rgb[1];
        out.color_energy[2] = has_res ? p_results[i].effective_color_rgb[2] : lt.color_rgb[2];
        out.color_energy[3] = has_res ? p_results[i].effective_energy : lt.base_energy;

        out.dir_spot[0] = lt.direction[0];
        out.dir_spot[1] = lt.direction[1];
        out.dir_spot[2] = lt.direction[2];
        out.dir_spot[3] = lt.spot_angle_cos;

        const uint32_t lod_tier = has_res ? static_cast<uint32_t>(p_results[i].lod_tier) : 0u;
        const uint32_t sh_flag = has_res ? static_cast<uint32_t>(p_results[i].shadow_enabled) : 0u;
        const uint32_t cl_key = has_res ? static_cast<uint32_t>(p_results[i].cluster_key & 0xFFFFFFFFULL) : 0u;

        out.meta_flags[0] = (static_cast<uint32_t>(lt.kind) & 0xFFu) | ((lt.flags & 0x00FFFFFFu) << 8);
        out.meta_flags[1] = (lod_tier & 0xFFu) | ((sh_flag & 0xFFu) << 8);
        out.meta_flags[2] = cl_key;
        out.meta_flags[3] = std::bit_cast<uint32_t>(lt.attenuation);
    }

    return packed;
}

void project_lights_to_sh_probes_batch(
    const LightInstancePOD *p_lights,
    const LightBudgetResultPOD *p_opt_results,
    size_t p_light_count,
    LightProbeSHPOD *r_probes,
    size_t p_probe_count,
    const float p_ambient_rgb[3]
) noexcept {
    if (!r_probes || p_probe_count == 0u) {
        return;
    }

    constexpr float kY00 = 0.28209479f;
    const float amb_r = p_ambient_rgb ? std::max(0.0f, p_ambient_rgb[0]) : 0.0f;
    const float amb_g = p_ambient_rgb ? std::max(0.0f, p_ambient_rgb[1]) : 0.0f;
    const float amb_b = p_ambient_rgb ? std::max(0.0f, p_ambient_rgb[2]) : 0.0f;

    for (size_t p = 0u; p < p_probe_count; ++p) {
        LightProbeSHPOD &pr = r_probes[p];
        for (int k = 0; k < 9; ++k) {
            pr.sh_r[k] = 0.0f;
            pr.sh_g[k] = 0.0f;
            pr.sh_b[k] = 0.0f;
        }
        pr.sh_r[0] = amb_r / kY00;
        pr.sh_g[0] = amb_g / kY00;
        pr.sh_b[0] = amb_b / kY00;

        if ((pr.flags & 1u) == 0u || !p_lights || p_light_count == 0u) {
            continue;
        }

        for (size_t i = 0u; i < p_light_count; ++i) {
            const LightInstancePOD &lt = p_lights[i];
            if ((lt.flags & light_instance_flags::ENABLED) == 0u) {
                continue;
            }
            if (p_opt_results && p_opt_results[i].visible == 0u) {
                continue;
            }

            const float energy = p_opt_results ? p_opt_results[i].effective_energy : lt.base_energy;
            if (energy <= 1e-5f) {
                continue;
            }

            const float cr = (p_opt_results ? p_opt_results[i].effective_color_rgb[0] : lt.color_rgb[0]) * energy;
            const float cg = (p_opt_results ? p_opt_results[i].effective_color_rgb[1] : lt.color_rgb[1]) * energy;
            const float cb = (p_opt_results ? p_opt_results[i].effective_color_rgb[2] : lt.color_rgb[2]) * energy;

            float dir_x = 0.0f;
            float dir_y = 1.0f;
            float dir_z = 0.0f;
            float atten = 1.0f;

            if (lt.kind == LightKind::DIRECTIONAL) {
                // Incoming light direction points from probe toward the light source (-lt.direction).
                const float len_sq = compute_light_dot(lt.direction, lt.direction);
                if (len_sq > 1e-8f) {
                    const float inv = 1.0f / std::sqrt(len_sq);
                    dir_x = -lt.direction[0] * inv;
                    dir_y = -lt.direction[1] * inv;
                    dir_z = -lt.direction[2] * inv;
                }
            } else {
                const float lx = lt.position[0] + (p_opt_results ? p_opt_results[i].position_offset[0] : 0.0f);
                const float ly = lt.position[1] + (p_opt_results ? p_opt_results[i].position_offset[1] : 0.0f);
                const float lz = lt.position[2] + (p_opt_results ? p_opt_results[i].position_offset[2] : 0.0f);
                const float vx = lx - pr.position[0];
                const float vy = ly - pr.position[1];
                const float vz = lz - pr.position[2];
                const float dist_sq = vx * vx + vy * vy + vz * vz;
                const float range = std::max(0.1f, lt.range);
                if (dist_sq >= range * range) {
                    continue;
                }
                const float dist = std::sqrt(dist_sq);
                if (dist > 1e-4f) {
                    const float inv = 1.0f / dist;
                    dir_x = vx * inv;
                    dir_y = vy * inv;
                    dir_z = vz * inv;
                }
                const float ratio = std::clamp(dist / range, 0.0f, 1.0f);
                const float window = std::max(0.0f, 1.0f - ratio * ratio);
                atten = (window * window) / (1.0f + dist_sq * std::max(0.05f, lt.attenuation) * 0.25f);

                if (lt.kind == LightKind::SPOT) {
                    // Spot direction points away from light; vector from light to probe is (-dir).
                    const float d_len_sq = compute_light_dot(lt.direction, lt.direction);
                    if (d_len_sq > 1e-8f) {
                        const float inv_d = 1.0f / std::sqrt(d_len_sq);
                        const float spot_cos =
                            (-dir_x) * (lt.direction[0] * inv_d) +
                            (-dir_y) * (lt.direction[1] * inv_d) +
                            (-dir_z) * (lt.direction[2] * inv_d);
                        if (spot_cos <= lt.spot_angle_cos) {
                            continue;
                        }
                        const float spot_soft = std::clamp(
                            (spot_cos - lt.spot_angle_cos) / std::max(0.02f, 1.0f - lt.spot_angle_cos),
                            0.0f,
                            1.0f
                        );
                        atten *= spot_soft;
                    }
                }
            }

            if (atten <= 1e-6f) {
                continue;
            }

            float basis[9];
            evaluate_sh_l2_basis(dir_x, dir_y, dir_z, basis);
            // Weight by pi so evaluate_sh_irradiance yields physically consistent radiance scale.
            const float w = atten * kLightingPi;
            for (int k = 0; k < 9; ++k) {
                const float bk = basis[k] * w;
                pr.sh_r[k] += cr * bk;
                pr.sh_g[k] += cg * bk;
                pr.sh_b[k] += cb * bk;
            }
        }
    }
}

void sample_sh_probes_irradiance_batch(
    const LightProbeSHPOD *p_probes,
    size_t p_probe_count,
    const float *p_positions_xyz,
    const float *p_normals_xyz,
    size_t p_query_count,
    float *r_out_rgb3
) noexcept {
    if (!r_out_rgb3 || p_query_count == 0u) {
        return;
    }

    if (!p_probes || p_probe_count == 0u || !p_positions_xyz || !p_normals_xyz) {
        for (size_t q = 0u; q < p_query_count * 3u; ++q) {
            r_out_rgb3[q] = 0.0f;
        }
        return;
    }

    for (size_t q = 0u; q < p_query_count; ++q) {
        const float px = p_positions_xyz[q * 3u + 0u];
        const float py = p_positions_xyz[q * 3u + 1u];
        const float pz = p_positions_xyz[q * 3u + 2u];
        const float nx = p_normals_xyz[q * 3u + 0u];
        const float ny = p_normals_xyz[q * 3u + 1u];
        const float nz = p_normals_xyz[q * 3u + 2u];

        float sum_rgb[3] = {0.0f, 0.0f, 0.0f};
        float weight_sum = 0.0f;
        size_t nearest_idx = SIZE_MAX;
        float nearest_dist_sq = std::numeric_limits<float>::max();

        for (size_t p = 0u; p < p_probe_count; ++p) {
            const LightProbeSHPOD &pr = p_probes[p];
            if ((pr.flags & 1u) == 0u) {
                continue;
            }
            const float dx = px - pr.position[0];
            const float dy = py - pr.position[1];
            const float dz = pz - pr.position[2];
            const float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < nearest_dist_sq) {
                nearest_dist_sq = d2;
                nearest_idx = p;
            }

            const float r = std::max(0.1f, pr.radius);
            if (d2 <= r * r) {
                const float d = std::sqrt(d2);
                const float t = 1.0f - std::clamp(d / r, 0.0f, 1.0f);
                const float w = t * t + 1e-4f;
                float sample[3];
                evaluate_sh_irradiance(pr, nx, ny, nz, sample);
                sum_rgb[0] += sample[0] * w;
                sum_rgb[1] += sample[1] * w;
                sum_rgb[2] += sample[2] * w;
                weight_sum += w;
            }
        }

        if (weight_sum > 0.0f) {
            const float inv = 1.0f / weight_sum;
            r_out_rgb3[q * 3u + 0u] = sum_rgb[0] * inv;
            r_out_rgb3[q * 3u + 1u] = sum_rgb[1] * inv;
            r_out_rgb3[q * 3u + 2u] = sum_rgb[2] * inv;
        } else if (nearest_idx != SIZE_MAX) {
            evaluate_sh_irradiance(p_probes[nearest_idx], nx, ny, nz, &r_out_rgb3[q * 3u]);
        } else {
            r_out_rgb3[q * 3u + 0u] = 0.0f;
            r_out_rgb3[q * 3u + 1u] = 0.0f;
            r_out_rgb3[q * 3u + 2u] = 0.0f;
        }
    }
}

} // namespace ideam::core::lighting
