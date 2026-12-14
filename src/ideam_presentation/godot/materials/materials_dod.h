#pragma once

/**
 * @file materials_dod.h
 * @brief Coarse `IDEAM_PRESENTATION_API` DOD coordinator bridging `MaterialFX` / `DataOrientedMaterials`
 *        with pure-core `materials_ops`.
 *
 * @note Thread-safety: Mutating track/sample/channel storage and reading telemetry must occur on the
 *       owning main thread.
 */

#include "export.h"
#include "core/materials/materials_common.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Non-`GDCLASS` DOD state coordinator driving batched effect tracks and channel resolution.
 */
class IDEAM_PRESENTATION_API MaterialsDOD {
private:
    std::vector<core::MaterialEffectTrackPOD> tracks_;
    std::vector<core::MaterialEffectSamplePOD> samples_;
    std::vector<core::MaterialResolvedChannelPOD> resolved_channels_;
    core::MaterialBatchTelemetryPOD telemetry_{};
    uint32_t next_track_id_ = 1u;

public:
    MaterialsDOD() = default;
    ~MaterialsDOD() = default;

    /** @brief Clears all tracks, samples, channels, and resets telemetry counters. */
    void clear();

    /** @brief Allocates a new `MaterialEffectTrackPOD` and returns its stable `track_id`. */
    uint32_t allocate_track(
        uint32_t p_effect_index,
        int32_t p_priority,
        float p_default_value,
        float p_duration,
        core::MaterialTrackEaseMode p_ease_mode,
        bool p_loop,
        bool p_ping_pong
    );

    /** @brief Direct mutable access to the contiguous track array. */
    [[nodiscard]] std::vector<core::MaterialEffectTrackPOD> &tracks() noexcept { return tracks_; }
    [[nodiscard]] const std::vector<core::MaterialEffectTrackPOD> &tracks() const noexcept { return tracks_; }

    /** @brief Direct mutable access to the contiguous sample staging array. */
    [[nodiscard]] std::vector<core::MaterialEffectSamplePOD> &samples() noexcept { return samples_; }
    [[nodiscard]] const std::vector<core::MaterialEffectSamplePOD> &samples() const noexcept { return samples_; }

    /** @brief Direct mutable access to the contiguous resolved channel array. */
    [[nodiscard]] std::vector<core::MaterialResolvedChannelPOD> &resolved_channels() noexcept {
        return resolved_channels_;
    }
    [[nodiscard]] const std::vector<core::MaterialResolvedChannelPOD> &resolved_channels() const noexcept {
        return resolved_channels_;
    }

    /** @brief Finds a track index by `p_track_id`, or `SIZE_MAX` if absent. */
    [[nodiscard]] size_t find_track_index(uint32_t p_track_id) const noexcept;

    /** @brief Advances all active tweening tracks by `p_delta` seconds. */
    uint32_t step_tracks(float p_delta);

    /** @brief Blends `samples_` into `resolved_channels_` using L2 `p_epsilon`. */
    uint32_t resolve_channels(float p_epsilon = 1e-4f);

    /** @brief Increments materialized asset / ORM packing telemetry counters. */
    void record_materialized_batch(uint32_t p_materialized_count, uint32_t p_packed_orm_count) noexcept;

    /** @brief Increments RID sync telemetry counter. */
    void record_rid_syncs(uint32_t p_sync_count) noexcept;

    /** @brief Returns the latest `MaterialBatchTelemetryPOD` snapshot. */
    [[nodiscard]] const core::MaterialBatchTelemetryPOD &get_telemetry() const noexcept { return telemetry_; }
};

} // namespace ideam::godot_ext
