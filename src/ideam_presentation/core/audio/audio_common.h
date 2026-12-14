#pragma once

/**
 * @file audio_common.h
 * @brief Pure C++26 DOD PODs, enums, and inline DSP/spatial/acoustic math helpers
 *        for `IdeamAudio` (`ideam_presentation`).
 *
 * Strictly pure C++26 with zero `godot_cpp` includes so `pure_core_env` compiles cleanly.
 *
 * @note Alignment & Layout: All hot PODs are `alignas(64)` with exact 64B sizes
 *       verified via `static_assert(std::is_trivially_copyable_v<...>)` and `sizeof` checks.
 * @note Thread-safety: Inline value helpers are stateless and thread-safe.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

/**
 * @brief Godot playback node pool category managed by `AudioStreamManager`.
 */
enum class AudioPlaybackMode : uint8_t {
    STREAM    = 0, ///< Non-positional `AudioStreamPlayer`
    STREAM_2D = 1, ///< 2D positional `AudioStreamPlayer2D`
    STREAM_3D = 2  ///< 3D spatial `AudioStreamPlayer3D`
};

/**
 * @brief Standard 7 perceptual acoustic frequency bands classified by `AudioFrequencyOctaveBandMetadataLogic`.
 */
enum class AudioPerceptualBand : uint8_t {
    SUB_BASS  = 0, ///< < 60 Hz
    BASS      = 1, ///< 60 .. 250 Hz
    LOW_MID   = 2, ///< 250 .. 500 Hz
    MID       = 3, ///< 500 .. 2000 Hz
    UPPER_MID = 4, ///< 2000 .. 4000 Hz
    PRESENCE  = 5, ///< 4000 .. 6000 Hz
    BRILLIANCE= 6, ///< >= 6000 Hz
    COUNT     = 7
};

/**
 * @brief Target mode for `AudioBusVolumeAndEffectSyncTransformLogic`.
 */
enum class AudioBusSyncMode : uint8_t {
    VOLUME_DB       = 0, ///< Direct decibel volume write
    LINEAR_TO_DB    = 1, ///< Convert linear gain [0..N] to dB before writing
    EFFECT_PROPERTY = 2  ///< Write a scalar property on an `AudioEffect` bus slot
};

/**
 * @brief Spectrum analyzer magnitude aggregation mode.
 */
enum class AudioSpectrumMagnitudeMode : uint8_t {
    AVERAGE  = 0, ///< Mean magnitude across the frequency bin range
    PEAK_MAX = 1  ///< Peak magnitude across the frequency bin range
};

/**
 * @brief Interpolation curve used for DOD-driven player volume fades.
 */
enum class AudioFadeCurve : uint8_t {
    LINEAR         = 0, ///< Linear decibel interpolation
    LOGARITHMIC_DB = 1, ///< Smooth perceptual fade in linear amplitude converted back to dB
    EQUAL_POWER    = 2, ///< Quarter-sine equal-power crossfade curve
    SMOOTHSTEP     = 3  ///< Hermite S-curve ease-in-out
};

/**
 * @brief Acoustic occlusion evaluation backend used by `DataOrientedAudio`.
 */
enum class AudioOcclusionMode : uint8_t {
    DISABLED      = 0, ///< Skip acoustic occlusion raycasts
    MESH_RAYCAST  = 1, ///< Evaluate registered `AudioOccluderMesh3D` triangle soup
    REGISTRY_HOOK = 2  ///< Dispatch via `"ideam.audio.mesh_occlusion"` `ToolRegistry` hook
};

namespace audio_emitter_flags {
inline constexpr uint32_t ENABLED           = 1u << 0;
inline constexpr uint32_t DOPPLER_ENABLED   = 1u << 1;
inline constexpr uint32_t OCCLUSION_ENABLED = 1u << 2;
inline constexpr uint32_t AIR_ABSORPTION    = 1u << 3;
inline constexpr uint32_t ACTIVE_VOICE      = 1u << 4;
} // namespace audio_emitter_flags

/**
 * @brief Contiguous 3D audio listener pose, velocity, and atmospheric rolloff config (64 bytes, `alignas(64)`).
 */
struct alignas(64) AudioListenerStatePOD {
    float position[3]     = {0.0f, 0.0f, 0.0f};  // 12B
    float speed_of_sound  = 343.0f;              // 4B  -> 16B
    float velocity[3]     = {0.0f, 0.0f, 0.0f};  // 12B
    float doppler_scale   = 1.0f;                // 4B  -> 32B
    float right[3]        = {1.0f, 0.0f, 0.0f};  // 12B
    float air_lpf_min_hz  = 800.0f;              // 4B  -> 48B
    float forward[3]      = {0.0f, 0.0f, -1.0f}; // 12B
    float air_lpf_max_hz  = 20000.0f;            // 4B  -> 64B
};

static_assert(sizeof(AudioListenerStatePOD) == 64, "AudioListenerStatePOD must be 64 bytes.");
static_assert(alignof(AudioListenerStatePOD) == 64, "AudioListenerStatePOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<AudioListenerStatePOD>, "AudioListenerStatePOD must be trivially copyable.");

/**
 * @brief Contiguous 3D spatial emitter input state (64 bytes, `alignas(64)`).
 */
struct alignas(64) AudioEmitterStatePOD {
    float position[3]            = {0.0f, 0.0f, 0.0f}; // 12B
    float unit_distance          = 2.0f;               // 4B  -> 16B
    float velocity[3]            = {0.0f, 0.0f, 0.0f}; // 12B
    float max_distance           = 100.0f;             // 4B  -> 32B
    float base_volume_db         = 0.0f;               // 4B
    float base_pitch_scale       = 1.0f;               // 4B
    float occlusion_transmission = 1.0f;               // 4B
    float occlusion_lpf_hz       = 20000.0f;           // 4B  -> 48B
    uint32_t voice_handle        = 0u;                 // 4B
    uint32_t flags               = audio_emitter_flags::ENABLED | audio_emitter_flags::DOPPLER_ENABLED | audio_emitter_flags::AIR_ABSORPTION; // 4B
    uint32_t reserved[2]         = {0u, 0u};           // 8B  -> 64B
};

static_assert(sizeof(AudioEmitterStatePOD) == 64, "AudioEmitterStatePOD must be 64 bytes.");
static_assert(alignof(AudioEmitterStatePOD) == 64, "AudioEmitterStatePOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<AudioEmitterStatePOD>, "AudioEmitterStatePOD must be trivially copyable.");

/**
 * @brief Evaluated 3D attenuation, Doppler, pan, and occlusion output for one emitter (64 bytes, `alignas(64)`).
 */
struct alignas(64) AudioSpatialEvalPOD {
    float gain_linear            = 0.0f;     // 4B
    float gain_db                = -80.0f;   // 4B
    float pitch_scale            = 1.0f;     // 4B
    float pan                    = 0.0f;     // 4B  -> 16B
    float lpf_hz                 = 20000.0f; // 4B
    float distance               = 0.0f;     // 4B
    float occlusion_transmission = 1.0f;     // 4B
    uint32_t occluded_hits       = 0u;       // 4B  -> 32B
    uint32_t reserved[8]         = {0u};     // 32B -> 64B
};

static_assert(sizeof(AudioSpatialEvalPOD) == 64, "AudioSpatialEvalPOD must be 64 bytes.");
static_assert(alignof(AudioSpatialEvalPOD) == 64, "AudioSpatialEvalPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<AudioSpatialEvalPOD>, "AudioSpatialEvalPOD must be trivially copyable.");

/**
 * @brief Active DOD volume fade track for pooled `AudioStreamPlayer*` instances (64 bytes, `alignas(64)`).
 */
struct alignas(64) AudioFadeTrackPOD {
    float start_db              = 0.0f;  // 4B
    float target_db             = 0.0f;  // 4B
    float current_db            = 0.0f;  // 4B
    float elapsed_sec           = 0.0f;  // 4B  -> 16B
    float duration_sec          = 0.5f;  // 4B
    int32_t player_id           = -1;    // 4B
    uint8_t playback_mode       = static_cast<uint8_t>(AudioPlaybackMode::STREAM); // 1B
    uint8_t curve               = static_cast<uint8_t>(AudioFadeCurve::LOGARITHMIC_DB); // 1B
    uint8_t stop_on_complete    = 0u;    // 1B
    uint8_t active              = 0u;    // 1B
    uint8_t completed_this_step = 0u;    // 1B
    uint8_t pad[3]              = {0u};  // 3B  -> 32B
    uint32_t user_tag_hash      = 0u;    // 4B
    uint32_t reserved[7]        = {0u};  // 28B -> 64B
};

static_assert(sizeof(AudioFadeTrackPOD) == 64, "AudioFadeTrackPOD must be 64 bytes.");
static_assert(alignof(AudioFadeTrackPOD) == 64, "AudioFadeTrackPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<AudioFadeTrackPOD>, "AudioFadeTrackPOD must be trivially copyable.");

/**
 * @brief Spectrum capture & onset detection configuration descriptor (64 bytes, `alignas(64)`).
 */
struct alignas(64) AudioSpectrumConfigPOD {
    float min_frequency_hz     = 20.0f;   // 4B
    float max_frequency_hz     = 16000.0f;// 4B
    float attack_smoothing     = 0.65f;   // 4B
    float release_smoothing    = 0.20f;   // 4B  -> 16B
    float peak_threshold       = 0.35f;   // 4B
    float onset_flux_threshold = 0.12f;   // 4B
    float envelope_decay       = 0.85f;   // 4B
    uint32_t num_bands         = 32u;     // 4B  -> 32B
    uint8_t magnitude_mode     = static_cast<uint8_t>(AudioSpectrumMagnitudeMode::PEAK_MAX); // 1B
    uint8_t logarithmic_bands  = 1u;      // 1B
    uint8_t require_onset_rise = 1u;      // 1B
    uint8_t pad                = 0u;      // 1B  -> 36B
    uint32_t reserved[7]       = {0u};    // 28B -> 64B
};

static_assert(sizeof(AudioSpectrumConfigPOD) == 64, "AudioSpectrumConfigPOD must be 64 bytes.");
static_assert(alignof(AudioSpectrumConfigPOD) == 64, "AudioSpectrumConfigPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<AudioSpectrumConfigPOD>, "AudioSpectrumConfigPOD must be trivially copyable.");

/**
 * @brief Aggregated DOD telemetry counters for `IdeamAudio` (64 bytes, `alignas(64)`).
 */
struct alignas(64) AudioBatchTelemetryPOD {
    uint32_t active_stream_players     = 0u; // 4B
    uint32_t active_stream_players_2d  = 0u; // 4B
    uint32_t active_stream_players_3d  = 0u; // 4B
    uint32_t active_fade_tracks        = 0u; // 4B  -> 16B
    uint32_t active_complex_playbacks  = 0u; // 4B
    uint32_t spatial_emitters_evaluated= 0u; // 4B
    uint32_t occluder_mesh_count       = 0u; // 4B
    uint32_t occluder_triangle_count   = 0u; // 4B  -> 32B
    uint32_t spectrum_bands_captured   = 0u; // 4B
    uint32_t onset_transients_detected = 0u; // 4B
    uint32_t cymatics_bridge_queries   = 0u; // 4B
    uint32_t cymatics_playlist_events  = 0u; // 4B  -> 48B
    uint32_t reserved[4]               = {0u}; // 16B -> 64B
};

static_assert(sizeof(AudioBatchTelemetryPOD) == 64, "AudioBatchTelemetryPOD must be 64 bytes.");
static_assert(alignof(AudioBatchTelemetryPOD) == 64, "AudioBatchTelemetryPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<AudioBatchTelemetryPOD>, "AudioBatchTelemetryPOD must be trivially copyable.");

/**
 * @brief Converts linear amplitude `[0..N]` into decibels clamped to `[-80.0, +24.0]`.
 */
[[nodiscard]] inline float audio_linear_to_db(float p_linear) noexcept {
    if (p_linear <= 1e-4f) {
        return -80.0f;
    }
    return std::clamp(20.0f * std::log10(p_linear), -80.0f, 24.0f);
}

/**
 * @brief Converts decibels `[-80..+24]` into linear amplitude.
 */
[[nodiscard]] inline float audio_db_to_linear(float p_db) noexcept {
    if (p_db <= -80.0f) {
        return 0.0f;
    }
    return std::pow(10.0f, std::clamp(p_db, -80.0f, 24.0f) * 0.05f);
}

/**
 * @brief Classifies a frequency in Hz into one of the 7 perceptual acoustic bands (`0..6`).
 */
[[nodiscard]] inline int32_t audio_classify_perceptual_band(float p_hz) noexcept {
    if (p_hz < 60.0f) return static_cast<int32_t>(AudioPerceptualBand::SUB_BASS);
    if (p_hz < 250.0f) return static_cast<int32_t>(AudioPerceptualBand::BASS);
    if (p_hz < 500.0f) return static_cast<int32_t>(AudioPerceptualBand::LOW_MID);
    if (p_hz < 2000.0f) return static_cast<int32_t>(AudioPerceptualBand::MID);
    if (p_hz < 4000.0f) return static_cast<int32_t>(AudioPerceptualBand::UPPER_MID);
    if (p_hz < 6000.0f) return static_cast<int32_t>(AudioPerceptualBand::PRESENCE);
    return static_cast<int32_t>(AudioPerceptualBand::BRILLIANCE);
}

/**
 * @brief Computes clamped ISO-style octave index (`0..12`) relative to C0 (`16.3516 Hz`).
 */
[[nodiscard]] inline uint8_t audio_compute_iso_octave(float p_hz) noexcept {
    const float ratio = std::max(1.0f, p_hz / 16.3516f);
    return static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(std::log2(ratio)), 0, 12));
}

/**
 * @brief Evaluates band frequency edge in Hz using logarithmic or linear spacing across `[p_min_hz, p_max_hz]`.
 */
[[nodiscard]] inline float audio_band_edge_hz(
    uint32_t p_idx,
    uint32_t p_count,
    float p_min_hz,
    float p_max_hz,
    bool p_log_spacing
) noexcept {
    const float safe_min = std::max(1.0f, p_min_hz);
    const float safe_max = std::max(safe_min + 1.0f, p_max_hz);
    if (p_count == 0u) {
        return safe_min;
    }
    const float u = std::clamp(static_cast<float>(p_idx) / static_cast<float>(p_count), 0.0f, 1.0f);
    if (p_log_spacing) {
        return safe_min * std::exp(std::log(safe_max / safe_min) * u);
    }
    return safe_min + (safe_max - safe_min) * u;
}

/**
 * @brief Evaluates fade curve progress `u in [0, 1]` and returns interpolated decibel level.
 */
[[nodiscard]] inline float audio_evaluate_fade_db(
    float p_start_db,
    float p_target_db,
    float p_u,
    AudioFadeCurve p_curve
) noexcept {
    const float t = std::clamp(p_u, 0.0f, 1.0f);
    switch (p_curve) {
        case AudioFadeCurve::LOGARITHMIC_DB: {
            const float lin_a = audio_db_to_linear(p_start_db);
            const float lin_b = audio_db_to_linear(p_target_db);
            return audio_linear_to_db(lin_a + (lin_b - lin_a) * t);
        }
        case AudioFadeCurve::EQUAL_POWER: {
            constexpr float HALF_PI = 1.5707963267948966f;
            const float lin_a = audio_db_to_linear(p_start_db);
            const float lin_b = audio_db_to_linear(p_target_db);
            const float wa = std::cos(t * HALF_PI);
            const float wb = std::sin(t * HALF_PI);
            return audio_linear_to_db(lin_a * wa + lin_b * wb);
        }
        case AudioFadeCurve::SMOOTHSTEP: {
            const float s = t * t * (3.0f - 2.0f * t);
            return p_start_db + (p_target_db - p_start_db) * s;
        }
        case AudioFadeCurve::LINEAR:
        default:
            return p_start_db + (p_target_db - p_start_db) * t;
    }
}

/**
 * @brief Computes constant-power stereo panning gains `(L, R)` for `p_pan in [-1, 1]`.
 */
inline void audio_constant_power_pan(float p_pan, float &r_gain_l, float &r_gain_r) noexcept {
    constexpr float QUARTER_PI = 0.7853981633974483f;
    const float clamped = std::clamp(p_pan, -1.0f, 1.0f);
    const float angle = (clamped + 1.0f) * QUARTER_PI;
    r_gain_l = std::cos(angle);
    r_gain_r = std::sin(angle);
}

/**
 * @brief Limits an audio sample via `tanh` soft-clipping or hard `[-1, 1]` clamping.
 */
[[nodiscard]] inline float audio_soft_clip_sample(float p_x, bool p_use_tanh) noexcept {
    return p_use_tanh ? std::tanh(p_x) : std::clamp(p_x, -1.0f, 1.0f);
}

/**
 * @brief Pure-C++ two-sided Möller-Trumbore ray-triangle segment intersection for acoustic occlusion.
 * @return `true` when the ray intersects inside `(eps, p_max_t - eps)`.
 */
[[nodiscard]] inline bool audio_ray_triangle_segment_hit(
    const float p_orig[3],
    const float p_dir[3],
    float p_max_t,
    const float p_v0[3],
    const float p_v1[3],
    const float p_v2[3],
    float &r_hit_t
) noexcept {
    constexpr float EPS = 1e-6f;
    const float e1[3] = {p_v1[0] - p_v0[0], p_v1[1] - p_v0[1], p_v1[2] - p_v0[2]};
    const float e2[3] = {p_v2[0] - p_v0[0], p_v2[1] - p_v0[1], p_v2[2] - p_v0[2]};

    const float pvec[3] = {
        p_dir[1] * e2[2] - p_dir[2] * e2[1],
        p_dir[2] * e2[0] - p_dir[0] * e2[2],
        p_dir[0] * e2[1] - p_dir[1] * e2[0]
    };
    const float det = e1[0] * pvec[0] + e1[1] * pvec[1] + e1[2] * pvec[2];
    if (std::abs(det) < EPS) {
        return false;
    }

    const float inv_det = 1.0f / det;
    const float tvec[3] = {p_orig[0] - p_v0[0], p_orig[1] - p_v0[1], p_orig[2] - p_v0[2]};
    const float u = (tvec[0] * pvec[0] + tvec[1] * pvec[1] + tvec[2] * pvec[2]) * inv_det;
    if (u < 0.0f || u > 1.0f) {
        return false;
    }

    const float qvec[3] = {
        tvec[1] * e1[2] - tvec[2] * e1[1],
        tvec[2] * e1[0] - tvec[0] * e1[2],
        tvec[0] * e1[1] - tvec[1] * e1[0]
    };
    const float v = (p_dir[0] * qvec[0] + p_dir[1] * qvec[1] + p_dir[2] * qvec[2]) * inv_det;
    if (v < 0.0f || (u + v) > 1.0f) {
        return false;
    }

    const float t = (e2[0] * qvec[0] + e2[1] * qvec[1] + e2[2] * qvec[2]) * inv_det;
    if (t > EPS && t < (p_max_t - EPS)) {
        r_hit_t = t;
        return true;
    }
    return false;
}

} // namespace ideam::core
