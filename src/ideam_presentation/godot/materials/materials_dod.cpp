#include "godot/materials/materials_dod.h"

#include "core/materials/materials_ops.h"

#include <algorithm>
#include <limits>

namespace ideam::godot_ext {

void MaterialsDOD::clear() {
    tracks_.clear();
    samples_.clear();
    resolved_channels_.clear();
    telemetry_     = core::MaterialBatchTelemetryPOD{};
    next_track_id_ = 1u;
}

uint32_t MaterialsDOD::allocate_track(
    uint32_t p_effect_index,
    int32_t p_priority,
    float p_default_value,
    float p_duration,
    core::MaterialTrackEaseMode p_ease_mode,
    bool p_loop,
    bool p_ping_pong
) {
    core::MaterialEffectTrackPOD trk{};
    trk.track_id      = next_track_id_++;
    trk.effect_index  = p_effect_index;
    trk.priority      = p_priority;
    trk.base_priority = p_priority;
    trk.ease_mode     = p_ease_mode;
    trk.current_value = std::clamp(p_default_value, 0.0f, 1.0f);
    trk.start_value   = trk.current_value;
    trk.target_value  = trk.current_value;
    trk.default_value = trk.current_value;
    trk.elapsed_time  = 0.0f;
    trk.duration      = std::max(0.0f, p_duration);
    trk.flags         = core::material_track_flags::ACTIVE | core::material_track_flags::DIRTY;
    if (p_loop) {
        trk.flags |= core::material_track_flags::LOOP;
    }
    if (p_ping_pong) {
        trk.flags |= core::material_track_flags::PING_PONG;
    }
    tracks_.push_back(trk);
    return trk.track_id;
}

size_t MaterialsDOD::find_track_index(uint32_t p_track_id) const noexcept {
    for (size_t i = 0u; i < tracks_.size(); ++i) {
        if (tracks_[i].track_id == p_track_id) {
            return i;
        }
    }
    return std::numeric_limits<size_t>::max();
}

uint32_t MaterialsDOD::step_tracks(float p_delta) {
    uint32_t completed = 0u;
    core::materials::step_material_effect_tracks_batch(tracks_.data(), tracks_.size(), p_delta, &completed);

    uint32_t active_cnt = 0u;
    for (const auto &t : tracks_) {
        if ((t.flags & core::material_track_flags::ACTIVE) != 0u) {
            ++active_cnt;
        }
    }

    telemetry_.active_track_count    = active_cnt;
    telemetry_.completed_track_count = completed;
    ++telemetry_.frame_counter;
    ++telemetry_.total_steps;
    return completed;
}

uint32_t MaterialsDOD::resolve_channels(float p_epsilon) {
    core::materials::resolve_material_channels_batch(
        samples_.data(),
        samples_.size(),
        resolved_channels_.data(),
        resolved_channels_.size(),
        p_epsilon
    );

    uint32_t dirty_cnt = 0u;
    for (const auto &ch : resolved_channels_) {
        if (ch.dirty != 0u) {
            ++dirty_cnt;
        }
    }

    telemetry_.resolved_channel_count = static_cast<uint32_t>(resolved_channels_.size());
    telemetry_.dirty_channel_count    = dirty_cnt;
    return dirty_cnt;
}

void MaterialsDOD::record_materialized_batch(uint32_t p_materialized_count, uint32_t p_packed_orm_count) noexcept {
    telemetry_.materialized_asset_count += p_materialized_count;
    telemetry_.packed_orm_count         += p_packed_orm_count;
}

void MaterialsDOD::record_rid_syncs(uint32_t p_sync_count) noexcept {
    telemetry_.rid_sync_count += p_sync_count;
}

} // namespace ideam::godot_ext
