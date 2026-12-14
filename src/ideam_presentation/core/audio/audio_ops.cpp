#include "core/audio/audio_ops.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ideam::core::audio {

namespace {

inline void normalize_vec3(const float p_v[3], const float p_fallback[3], float r_out[3]) noexcept {
    const float len_sq = p_v[0] * p_v[0] + p_v[1] * p_v[1] + p_v[2] * p_v[2];
    if (len_sq > 1e-8f) {
        const float inv = 1.0f / std::sqrt(len_sq);
        r_out[0] = p_v[0] * inv;
        r_out[1] = p_v[1] * inv;
        r_out[2] = p_v[2] * inv;
    } else {
        r_out[0] = p_fallback[0];
        r_out[1] = p_fallback[1];
        r_out[2] = p_fallback[2];
    }
}

[[nodiscard]] inline float dot3(const float a[3], const float b[3]) noexcept {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

} // namespace

void evaluate_spatial_audio_batch(
    const AudioListenerStatePOD &p_listener,
    const AudioEmitterStatePOD *p_emitters,
    AudioSpatialEvalPOD *r_evals,
    size_t p_count
) noexcept {
    if (!p_emitters || !r_evals || p_count == 0u) {
        return;
    }

    constexpr float DEFAULT_RIGHT[3] = {1.0f, 0.0f, 0.0f};
    float right_dir[3];
    normalize_vec3(p_listener.right, DEFAULT_RIGHT, right_dir);

    const float c = std::max(10.0f, p_listener.speed_of_sound);
    const float doppler_scale = std::max(0.0f, p_listener.doppler_scale);
    const float min_lpf = std::clamp(p_listener.air_lpf_min_hz, 100.0f, 20000.0f);
    const float max_lpf = std::clamp(std::max(min_lpf, p_listener.air_lpf_max_hz), 100.0f, 24000.0f);

    for (size_t i = 0; i < p_count; ++i) {
        const AudioEmitterStatePOD &em = p_emitters[i];
        AudioSpatialEvalPOD &out = r_evals[i];

        if ((em.flags & audio_emitter_flags::ENABLED) == 0u) {
            out.gain_linear = 0.0f;
            out.gain_db     = -80.0f;
            out.pitch_scale = std::max(0.01f, em.base_pitch_scale);
            out.pan         = 0.0f;
            out.lpf_hz      = max_lpf;
            out.distance    = 0.0f;
            out.occlusion_transmission = 1.0f;
            continue;
        }

        const float dx = em.position[0] - p_listener.position[0];
        const float dy = em.position[1] - p_listener.position[1];
        const float dz = em.position[2] - p_listener.position[2];
        const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);

        const float unit_d = std::max(1e-3f, em.unit_distance);
        const float max_d  = std::max(unit_d + 1e-2f, em.max_distance);

        out.distance = dist;
        out.occlusion_transmission = std::clamp(em.occlusion_transmission, 0.0f, 1.0f);

        if (dist >= max_d) {
            out.gain_linear = 0.0f;
            out.gain_db     = -80.0f;
            out.pan         = 0.0f;
            out.pitch_scale = std::max(0.01f, em.base_pitch_scale);
            out.lpf_hz      = min_lpf;
            continue;
        }

        float dir[3] = {0.0f, 0.0f, -1.0f};
        if (dist > 1e-5f) {
            const float inv = 1.0f / dist;
            dir[0] = dx * inv;
            dir[1] = dy * inv;
            dir[2] = dz * inv;
        }

        const float clamped_d = std::max(unit_d, dist);
        const float window = 1.0f - std::clamp((dist - unit_d) / (max_d - unit_d), 0.0f, 1.0f);
        float gain = (unit_d / clamped_d) * (window * window);

        if ((em.flags & audio_emitter_flags::OCCLUSION_ENABLED) != 0u) {
            gain *= out.occlusion_transmission;
        }

        const float base_lin = audio_db_to_linear(em.base_volume_db);
        out.gain_linear = std::max(0.0f, gain * base_lin);
        out.gain_db     = audio_linear_to_db(out.gain_linear);
        out.pan         = std::clamp(dot3(dir, right_dir), -1.0f, 1.0f);

        float lpf = max_lpf;
        if ((em.flags & audio_emitter_flags::AIR_ABSORPTION) != 0u) {
            const float dist_u = std::clamp(dist / max_d, 0.0f, 1.0f);
            lpf = max_lpf + (min_lpf - max_lpf) * dist_u;
        }
        if ((em.flags & audio_emitter_flags::OCCLUSION_ENABLED) != 0u) {
            lpf = std::min(lpf, std::clamp(em.occlusion_lpf_hz, 200.0f, max_lpf));
        }
        out.lpf_hz = lpf;

        float pitch = std::max(0.01f, em.base_pitch_scale);
        if (doppler_scale > 0.0f && (em.flags & audio_emitter_flags::DOPPLER_ENABLED) != 0u) {
            const float v_listener = dot3(p_listener.velocity, dir) * doppler_scale;
            const float v_source   = dot3(em.velocity, dir) * doppler_scale;
            const float numer      = std::max(10.0f, c + v_listener);
            const float denom      = std::max(10.0f, c + v_source);
            pitch *= std::clamp(numer / denom, 0.25f, 4.0f);
        }
        out.pitch_scale = std::clamp(pitch, 0.05f, 4.0f);
    }
}

void evaluate_mesh_acoustic_occlusion_single(
    const float p_listener[3],
    const float p_emitter[3],
    const float *p_verts_xyz3,
    size_t p_vert_count,
    const uint32_t *p_indices,
    size_t p_index_count,
    float p_transmission_per_hit,
    uint32_t p_max_hits,
    uint32_t &r_hit_count,
    float &r_transmission,
    float &r_lpf_hz
) noexcept {
    r_hit_count    = 0u;
    r_transmission = 1.0f;
    r_lpf_hz       = 20000.0f;

    if (!p_listener || !p_emitter || !p_verts_xyz3 || p_vert_count < 3u) {
        return;
    }

    const float dx = p_emitter[0] - p_listener[0];
    const float dy = p_emitter[1] - p_listener[1];
    const float dz = p_emitter[2] - p_listener[2];
    const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (dist <= 1e-4f) {
        return;
    }

    const float inv_dist = 1.0f / dist;
    const float dir[3] = {dx * inv_dist, dy * inv_dist, dz * inv_dist};
    const float tx_per_hit = std::clamp(p_transmission_per_hit, 0.05f, 1.0f);
    const uint32_t hit_cap = (p_max_hits > 0u) ? p_max_hits : 8u;

    uint32_t hits = 0u;
    if (p_indices && p_index_count >= 3u) {
        const size_t tri_count = p_index_count / 3u;
        for (size_t t = 0; t < tri_count && hits < hit_cap; ++t) {
            const uint32_t i0 = p_indices[t * 3u + 0u];
            const uint32_t i1 = p_indices[t * 3u + 1u];
            const uint32_t i2 = p_indices[t * 3u + 2u];
            if (i0 >= p_vert_count || i1 >= p_vert_count || i2 >= p_vert_count) {
                continue;
            }
            float hit_t = 0.0f;
            if (audio_ray_triangle_segment_hit(
                    p_listener, dir, dist,
                    p_verts_xyz3 + static_cast<size_t>(i0) * 3u,
                    p_verts_xyz3 + static_cast<size_t>(i1) * 3u,
                    p_verts_xyz3 + static_cast<size_t>(i2) * 3u,
                    hit_t)) {
                ++hits;
            }
        }
    } else {
        const size_t tri_count = p_vert_count / 3u;
        for (size_t t = 0; t < tri_count && hits < hit_cap; ++t) {
            const size_t base = t * 9u;
            float hit_t = 0.0f;
            if (audio_ray_triangle_segment_hit(
                    p_listener, dir, dist,
                    p_verts_xyz3 + base + 0u,
                    p_verts_xyz3 + base + 3u,
                    p_verts_xyz3 + base + 6u,
                    hit_t)) {
                ++hits;
            }
        }
    }

    r_hit_count = hits;
    if (hits > 0u) {
        r_transmission = std::pow(tx_per_hit, static_cast<float>(hits));
        r_lpf_hz       = std::clamp(800.0f + 19200.0f * r_transmission, 600.0f, 20000.0f);
    }
}

void evaluate_mesh_acoustic_occlusion_batch(
    const float p_listener[3],
    const float *p_emitter_positions_xyz3,
    size_t p_emitter_count,
    const float *p_verts_xyz3,
    size_t p_vert_count,
    const uint32_t *p_indices,
    size_t p_index_count,
    float p_transmission_per_hit,
    uint32_t p_max_hits,
    uint32_t *r_hit_counts,
    float *r_transmissions,
    float *r_lpf_hz
) noexcept {
    if (!p_listener || !p_emitter_positions_xyz3 || p_emitter_count == 0u) {
        return;
    }

    for (size_t i = 0; i < p_emitter_count; ++i) {
        uint32_t hits = 0u;
        float tx = 1.0f;
        float lpf = 20000.0f;
        evaluate_mesh_acoustic_occlusion_single(
            p_listener,
            p_emitter_positions_xyz3 + i * 3u,
            p_verts_xyz3,
            p_vert_count,
            p_indices,
            p_index_count,
            p_transmission_per_hit,
            p_max_hits,
            hits,
            tx,
            lpf
        );
        if (r_hit_counts) r_hit_counts[i] = hits;
        if (r_transmissions) r_transmissions[i] = tx;
        if (r_lpf_hz) r_lpf_hz[i] = lpf;
    }
}

uint32_t step_audio_fades_batch(
    AudioFadeTrackPOD *r_tracks,
    size_t p_count,
    float p_delta
) noexcept {
    if (!r_tracks || p_count == 0u) {
        return 0u;
    }

    const float dt = std::max(0.0f, p_delta);
    uint32_t still_active = 0u;

    for (size_t i = 0; i < p_count; ++i) {
        AudioFadeTrackPOD &tr = r_tracks[i];
        tr.completed_this_step = 0u;
        if (tr.active == 0u) {
            continue;
        }

        if (tr.duration_sec <= 1e-5f) {
            tr.elapsed_sec         = tr.duration_sec;
            tr.current_db          = tr.target_db;
            tr.active              = 0u;
            tr.completed_this_step = 1u;
            continue;
        }

        tr.elapsed_sec += dt;
        const float u = std::clamp(tr.elapsed_sec / tr.duration_sec, 0.0f, 1.0f);
        tr.current_db = audio_evaluate_fade_db(
            tr.start_db,
            tr.target_db,
            u,
            static_cast<AudioFadeCurve>(tr.curve)
        );

        if (u >= 1.0f) {
            tr.current_db          = tr.target_db;
            tr.active              = 0u;
            tr.completed_this_step = 1u;
        } else {
            ++still_active;
        }
    }

    return still_active;
}

uint32_t smooth_spectrum_and_detect_onsets_batch(
    const AudioSpectrumConfigPOD &p_cfg,
    const float *p_raw_bands,
    float *r_smoothed_bands,
    float *r_envelopes,
    uint8_t *r_onset_flags,
    size_t p_count
) noexcept {
    if (!p_raw_bands || !r_smoothed_bands || p_count == 0u) {
        return 0u;
    }

    const float atk = std::clamp(p_cfg.attack_smoothing, 0.01f, 1.0f);
    const float rel = std::clamp(p_cfg.release_smoothing, 0.01f, 1.0f);
    const float decay = std::clamp(p_cfg.envelope_decay, 0.0f, 0.999f);
    const bool rise_req = (p_cfg.require_onset_rise != 0u);

    uint32_t onset_count = 0u;
    for (size_t i = 0; i < p_count; ++i) {
        const float raw = std::max(0.0f, p_raw_bands[i]);
        const float cur = r_smoothed_bands[i];
        const float alpha = (raw >= cur) ? atk : rel;
        const float smoothed = cur + (raw - cur) * alpha;
        r_smoothed_bands[i] = smoothed;

        bool triggered = (smoothed >= p_cfg.peak_threshold);
        if (r_envelopes) {
            const float prev_env = r_envelopes[i];
            const float flux = smoothed - prev_env;
            if (rise_req) {
                triggered = triggered && (flux >= p_cfg.onset_flux_threshold);
            } else {
                triggered = triggered || (flux >= p_cfg.onset_flux_threshold);
            }
            r_envelopes[i] = std::max(smoothed, prev_env * decay);
        }

        if (r_onset_flags) {
            r_onset_flags[i] = triggered ? 1u : 0u;
        }
        if (triggered) {
            ++onset_count;
        }
    }

    return onset_count;
}

void classify_frequency_bands_batch(
    const float *p_opt_frequencies_hz,
    size_t p_count,
    float p_min_hz,
    float p_max_hz,
    bool p_log_spacing,
    int32_t *r_band_ids,
    uint32_t *r_group_masks,
    uint8_t *r_octaves
) noexcept {
    if (!r_band_ids || p_count == 0u) {
        return;
    }

    const float safe_min = std::max(1.0f, p_min_hz);
    const float safe_max = std::max(safe_min + 1.0f, p_max_hz);
    const float log_ratio = std::log(safe_max / safe_min);

    for (size_t i = 0; i < p_count; ++i) {
        float hz = safe_min;
        if (p_opt_frequencies_hz) {
            hz = std::max(1.0f, p_opt_frequencies_hz[i]);
        } else {
            const float u = (p_count > 1u)
                ? (static_cast<float>(i) / static_cast<float>(p_count - 1u))
                : 0.0f;
            hz = p_log_spacing
                ? (safe_min * std::exp(log_ratio * u))
                : (safe_min + (safe_max - safe_min) * u);
        }

        const int32_t band_id = audio_classify_perceptual_band(hz);
        r_band_ids[i] = band_id;

        if (r_group_masks) {
            r_group_masks[i] = (1u << static_cast<uint32_t>(band_id));
        }
        if (r_octaves) {
            r_octaves[i] = audio_compute_iso_octave(hz);
        }
    }
}

void synthesize_pcm_frames_batch(
    const float *p_src,
    size_t p_frame_count,
    bool p_src_is_stereo,
    float p_master_gain,
    float p_stereo_pan,
    bool p_soft_clip,
    float *r_dst_stereo_xy2
) noexcept {
    if (!p_src || !r_dst_stereo_xy2 || p_frame_count == 0u) {
        return;
    }

    const float gain = std::max(0.0f, p_master_gain);
    float pan_l = 1.0f;
    float pan_r = 1.0f;
    audio_constant_power_pan(p_stereo_pan, pan_l, pan_r);
    const float mono_l = pan_l * gain;
    const float mono_r = pan_r * gain;

    for (size_t i = 0; i < p_frame_count; ++i) {
        float lx = 0.0f;
        float ry = 0.0f;
        if (p_src_is_stereo) {
            lx = p_src[i * 2u + 0u] * gain;
            ry = p_src[i * 2u + 1u] * gain;
        } else {
            const float m = p_src[i];
            lx = m * mono_l;
            ry = m * mono_r;
        }
        r_dst_stereo_xy2[i * 2u + 0u] = audio_soft_clip_sample(lx, p_soft_clip);
        r_dst_stereo_xy2[i * 2u + 1u] = audio_soft_clip_sample(ry, p_soft_clip);
    }
}

} // namespace ideam::core::audio
