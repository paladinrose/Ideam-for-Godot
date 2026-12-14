#pragma once

/**
 * @file audio_dod.h
 * @brief Coarse `IDEAM_PRESENTATION_API` DOD coordinator bridging `DataOrientedAudio`,
 *        `AudioStreamManager`, `SpatialAudioEmitter3D`, and `AudioOccluderMesh3D`
 *        with pure-core `audio_ops`.
 *
 * @note Thread-safety: Mutating contiguous SoA/POD audio buffers and stepping batches
 *       must run on the Godot main thread.
 */

#include "export.h"
#include "core/audio/audio_common.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Registered world-space occluder triangle soup owned by `AudioDOD`.
 */
struct IDEAM_PRESENTATION_API AudioOccluderMeshDOD {
    uint64_t id                  = 0ULL;
    float transmission_per_hit   = 0.45f;
    std::vector<float> verts_xyz3;
    std::vector<uint32_t> indices_u32;

    [[nodiscard]] size_t triangle_count() const noexcept {
        if (!indices_u32.empty()) {
            return indices_u32.size() / 3u;
        }
        return verts_xyz3.size() / 9u;
    }
};

/**
 * @brief Non-`GDCLASS` DOD state coordinator driving audio fades, 3D attenuation/Doppler,
 *        mesh acoustic occlusion, spectrum/onset smoothing, and `IdeamAudio` telemetry.
 */
class IDEAM_PRESENTATION_API AudioDOD {
private:
    core::AudioListenerStatePOD listener_{};
    core::AudioSpectrumConfigPOD spectrum_cfg_{};
    std::vector<core::AudioEmitterStatePOD> emitter_inputs_;
    std::vector<core::AudioSpatialEvalPOD> emitter_outputs_;
    std::vector<core::AudioFadeTrackPOD> fade_tracks_;
    std::vector<AudioOccluderMeshDOD> occluders_;
    std::vector<float> spectrum_bands_;
    std::vector<float> spectrum_envelopes_;
    std::vector<uint8_t> spectrum_onsets_;
    core::AudioBatchTelemetryPOD telemetry_{};

public:
    AudioDOD() = default;
    ~AudioDOD() = default;

    AudioDOD(const AudioDOD &) = delete;
    AudioDOD &operator=(const AudioDOD &) = delete;

    /** @brief Resets all scratch buffers, occluders, fades, and telemetry counters. */
    void clear() noexcept;

    /** @brief Sets the active 3D listener pose, velocity, and atmospheric rolloff state. */
    void set_listener(const core::AudioListenerStatePOD &p_listener) noexcept { listener_ = p_listener; }
    [[nodiscard]] const core::AudioListenerStatePOD &get_listener() const noexcept { return listener_; }

    /** @brief Sets spectrum capture and onset detection configuration. */
    void set_spectrum_config(const core::AudioSpectrumConfigPOD &p_cfg) noexcept { spectrum_cfg_ = p_cfg; }
    [[nodiscard]] const core::AudioSpectrumConfigPOD &get_spectrum_config() const noexcept { return spectrum_cfg_; }

    /** @brief Enqueues or replaces an active fade track on `(p_mode, p_player_id)`. */
    void enqueue_fade(const core::AudioFadeTrackPOD &p_track);
    /** @brief Cancels any active fade on `(p_mode, p_player_id)`. */
    void cancel_fade(core::AudioPlaybackMode p_mode, int32_t p_player_id) noexcept;
    /** @brief Steps all active fade tracks over `p_delta` and compacts completed inactive entries on demand. */
    uint32_t step_fades(float p_delta, std::vector<core::AudioFadeTrackPOD> &r_stepped_out);
    /** @brief Removes inactive fade tracks after callers have consumed `completed_this_step`. */
    void compact_inactive_fades() noexcept;
    [[nodiscard]] uint32_t active_fade_count() const noexcept;

    /** @brief Inserts or updates a world-space occluder triangle mesh identified by `p_id`. */
    void upsert_occluder_mesh(
        uint64_t p_id,
        const std::vector<float> &p_verts_xyz3,
        const std::vector<uint32_t> &p_indices_u32,
        float p_transmission_per_hit
    );
    /** @brief Removes the occluder mesh identified by `p_id`. */
    void remove_occluder_mesh(uint64_t p_id) noexcept;
    /** @brief Clears all registered occluder meshes. */
    void clear_occluders() noexcept;
    [[nodiscard]] uint32_t get_occluder_count() const noexcept { return static_cast<uint32_t>(occluders_.size()); }
    [[nodiscard]] uint32_t get_total_occluder_triangles() const noexcept;

    /** @brief Evaluates combined acoustic occlusion across all registered occluder meshes for one segment. */
    void evaluate_occlusion_segment(
        const float p_listener[3],
        const float p_emitter[3],
        float p_override_transmission_per_hit,
        uint32_t p_max_hits,
        uint32_t &r_hit_count,
        float &r_transmission,
        float &r_lpf_hz
    ) const noexcept;

    /** @brief Evaluates combined acoustic occlusion across a batch of 3D emitter positions. */
    void evaluate_occlusion_batch(
        const float p_listener[3],
        const float *p_emitter_positions_xyz3,
        size_t p_emitter_count,
        float p_override_transmission_per_hit,
        uint32_t p_max_hits,
        uint32_t *r_hit_counts,
        float *r_transmissions,
        float *r_lpf_hz
    ) const noexcept;

    /** @brief Stages contiguous emitter inputs and evaluates spatial attenuation/Doppler/pan/LPF. */
    [[nodiscard]] std::vector<core::AudioEmitterStatePOD> &emitter_inputs_mut() noexcept { return emitter_inputs_; }
    [[nodiscard]] const std::vector<core::AudioSpatialEvalPOD> &emitter_outputs() const noexcept { return emitter_outputs_; }
    void evaluate_spatial_batch();

    /** @brief Smooths raw spectrum bands and detects onset transients. */
    uint32_t update_spectrum_and_onsets(const float *p_raw_bands, size_t p_count);
    [[nodiscard]] const std::vector<float> &spectrum_bands() const noexcept { return spectrum_bands_; }
    [[nodiscard]] const std::vector<float> &spectrum_envelopes() const noexcept { return spectrum_envelopes_; }
    [[nodiscard]] const std::vector<uint8_t> &spectrum_onsets() const noexcept { return spectrum_onsets_; }

    /** @brief Mutable access to `AudioBatchTelemetryPOD`. */
    [[nodiscard]] core::AudioBatchTelemetryPOD &telemetry_mut() noexcept { return telemetry_; }
    /** @brief Read-only access to `AudioBatchTelemetryPOD`. */
    [[nodiscard]] const core::AudioBatchTelemetryPOD &get_telemetry() const noexcept { return telemetry_; }
};

} // namespace ideam::godot_ext
