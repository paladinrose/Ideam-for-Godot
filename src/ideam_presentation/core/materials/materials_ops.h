#pragma once

/**
 * @file materials_ops.h
 * @brief Coarse `IDEAM_PRESENTATION_API` pure C++26 DOD batch kernels for `IdeamMaterials`.
 *
 * Compiled under `pure_core_env` with zero `godot_cpp` dependencies.
 *
 * @note Thread-safety: Stateless batch functions operating solely on caller-owned POD arrays.
 */

#include "export.h"
#include "core/materials/materials_common.h"

#include <cstddef>
#include <cstdint>

namespace ideam::core::materials {

/**
 * @brief Advances all tweening `MaterialEffectTrackPOD` elements by `p_delta` seconds.
 * @param p_tracks Contiguous array of effect tracks.
 * @param p_count Number of elements in `p_tracks`.
 * @param p_delta Frame delta time in seconds (clamped `>= 0.0f`).
 * @param r_completed_count Optional out-counter of tracks that completed a non-looping tween this step.
 */
IDEAM_PRESENTATION_API void step_material_effect_tracks_batch(
    MaterialEffectTrackPOD *p_tracks,
    size_t p_count,
    float p_delta,
    uint32_t *r_completed_count = nullptr
) noexcept;

/**
 * @brief Blends active `MaterialEffectSamplePOD` contributions into `MaterialResolvedChannelPOD` slots.
 *
 * Resolves `PRIORITY`, `ADD`, `AVERAGE`, and `PRIORITY_AVERAGE` per channel hash, falls back to
 * `base_float` / `base_rgba` / `base_bool` when no active sample targets a channel, and marks
 * `dirty = 1` whenever the resolved value differs from the previous value beyond `p_epsilon`.
 */
IDEAM_PRESENTATION_API void resolve_material_channels_batch(
    const MaterialEffectSamplePOD *p_samples,
    size_t p_sample_count,
    MaterialResolvedChannelPOD *p_channels,
    size_t p_channel_count,
    float p_epsilon = 1e-4f
) noexcept;

/**
 * @brief Computes variant sort keys and bucket IDs across a batch of `MaterialVariantKeyPOD`s.
 */
IDEAM_PRESENTATION_API void compute_material_variant_buckets_batch(
    MaterialVariantKeyPOD *p_keys,
    size_t p_count,
    int32_t p_num_buckets,
    bool p_fold_lod = true,
    bool p_fold_group_mask = true
) noexcept;

} // namespace ideam::core::materials
