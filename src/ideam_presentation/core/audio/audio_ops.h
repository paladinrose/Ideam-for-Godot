#pragma once

/**
 * @file audio_ops.h
 * @brief Coarse `IDEAM_PRESENTATION_API` pure C++26 DOD batch kernels for `IdeamAudio`.
 *
 * Compiled under `pure_core_env` with zero `godot_cpp` dependencies.
 *
 * @note Thread-safety: Stateless batch kernels operating solely on caller-owned POD/SoA buffers.
 */

#include "export.h"
#include "core/audio/audio_common.h"

#include <cstddef>
#include <cstdint>

namespace ideam::core::audio {

/**
 * @brief Evaluates 3D distance attenuation, azimuth pan, air-absorption LPF cutoff,
 *        occlusion attenuation, and Doppler pitch shift across contiguous emitters.
 */
IDEAM_PRESENTATION_API void evaluate_spatial_audio_batch(
    const AudioListenerStatePOD &p_listener,
    const AudioEmitterStatePOD *p_emitters,
    AudioSpatialEvalPOD *r_evals,
    size_t p_count
) noexcept;

/**
 * @brief Evaluates acoustic ray-triangle occlusion along the line segment `[p_listener, p_emitter]`
 *        against an indexed or non-indexed triangle mesh (`p_verts_xyz3`).
 */
IDEAM_PRESENTATION_API void evaluate_mesh_acoustic_occlusion_single(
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
) noexcept;

/**
 * @brief Evaluates acoustic ray-triangle occlusion across a batch of 3D emitter positions.
 */
IDEAM_PRESENTATION_API void evaluate_mesh_acoustic_occlusion_batch(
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
) noexcept;

/**
 * @brief Steps contiguous `AudioFadeTrackPOD` entries over `p_delta` seconds.
 * @return Number of fade tracks still active after stepping.
 */
IDEAM_PRESENTATION_API uint32_t step_audio_fades_batch(
    AudioFadeTrackPOD *r_tracks,
    size_t p_count,
    float p_delta
) noexcept;

/**
 * @brief Smooths captured spectrum band magnitudes with asymmetric attack/release AR filters,
 *        updates peak envelopes, and detects onset transients.
 * @return Total onset transients triggered across `p_count` bands.
 */
IDEAM_PRESENTATION_API uint32_t smooth_spectrum_and_detect_onsets_batch(
    const AudioSpectrumConfigPOD &p_cfg,
    const float *p_raw_bands,
    float *r_smoothed_bands,
    float *r_envelopes,
    uint8_t *r_onset_flags,
    size_t p_count
) noexcept;

/**
 * @brief Classifies explicit frequencies (or synthesized bin centers) into 7 perceptual bands,
 *        7-bit group masks, and ISO octave numbers.
 */
IDEAM_PRESENTATION_API void classify_frequency_bands_batch(
    const float *p_opt_frequencies_hz,
    size_t p_count,
    float p_min_hz,
    float p_max_hz,
    bool p_log_spacing,
    int32_t *r_band_ids,
    uint32_t *r_group_masks,
    uint8_t *r_octaves
) noexcept;

/**
 * @brief Converts mono or stereo PCM frames into gain-staged, constant-power panned,
 *        soft-clipped interleaved stereo frames (`float[2]` per frame).
 */
IDEAM_PRESENTATION_API void synthesize_pcm_frames_batch(
    const float *p_src,
    size_t p_frame_count,
    bool p_src_is_stereo,
    float p_master_gain,
    float p_stereo_pan,
    bool p_soft_clip,
    float *r_dst_stereo_xy2
) noexcept;

} // namespace ideam::core::audio
