#include "godot/audio/audio_dod.h"

#include "core/audio/audio_ops.h"

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

void AudioDOD::clear() noexcept {
    listener_ = core::AudioListenerStatePOD{};
    spectrum_cfg_ = core::AudioSpectrumConfigPOD{};
    emitter_inputs_.clear();
    emitter_outputs_.clear();
    fade_tracks_.clear();
    occluders_.clear();
    spectrum_bands_.clear();
    spectrum_envelopes_.clear();
    spectrum_onsets_.clear();
    telemetry_ = core::AudioBatchTelemetryPOD{};
}

void AudioDOD::enqueue_fade(const core::AudioFadeTrackPOD &p_track) {
    for (core::AudioFadeTrackPOD &existing : fade_tracks_) {
        if (existing.active != 0u &&
            existing.playback_mode == p_track.playback_mode &&
            existing.player_id == p_track.player_id) {
            existing = p_track;
            existing.active = 1u;
            existing.completed_this_step = 0u;
            return;
        }
    }
    core::AudioFadeTrackPOD copy = p_track;
    copy.active = 1u;
    copy.completed_this_step = 0u;
    fade_tracks_.push_back(copy);
}

void AudioDOD::cancel_fade(core::AudioPlaybackMode p_mode, int32_t p_player_id) noexcept {
    const uint8_t mode_u8 = static_cast<uint8_t>(p_mode);
    for (core::AudioFadeTrackPOD &tr : fade_tracks_) {
        if (tr.playback_mode == mode_u8 && tr.player_id == p_player_id) {
            tr.active = 0u;
            tr.completed_this_step = 0u;
        }
    }
}

uint32_t AudioDOD::step_fades(float p_delta, std::vector<core::AudioFadeTrackPOD> &r_stepped_out) {
    r_stepped_out.clear();
    if (fade_tracks_.empty()) {
        return 0u;
    }
    const uint32_t active = core::audio::step_audio_fades_batch(
        fade_tracks_.data(),
        fade_tracks_.size(),
        p_delta
    );
    r_stepped_out = fade_tracks_;
    compact_inactive_fades();
    return active;
}

void AudioDOD::compact_inactive_fades() noexcept {
    fade_tracks_.erase(
        std::remove_if(
            fade_tracks_.begin(),
            fade_tracks_.end(),
            [](const core::AudioFadeTrackPOD &p_tr) { return p_tr.active == 0u; }
        ),
        fade_tracks_.end()
    );
}

uint32_t AudioDOD::active_fade_count() const noexcept {
    uint32_t count = 0u;
    for (const core::AudioFadeTrackPOD &tr : fade_tracks_) {
        if (tr.active != 0u) {
            ++count;
        }
    }
    return count;
}

void AudioDOD::upsert_occluder_mesh(
    uint64_t p_id,
    const std::vector<float> &p_verts_xyz3,
    const std::vector<uint32_t> &p_indices_u32,
    float p_transmission_per_hit
) {
    for (AudioOccluderMeshDOD &occ : occluders_) {
        if (occ.id == p_id) {
            occ.verts_xyz3           = p_verts_xyz3;
            occ.indices_u32          = p_indices_u32;
            occ.transmission_per_hit = std::clamp(p_transmission_per_hit, 0.05f, 1.0f);
            return;
        }
    }
    AudioOccluderMeshDOD entry;
    entry.id                   = p_id;
    entry.verts_xyz3           = p_verts_xyz3;
    entry.indices_u32          = p_indices_u32;
    entry.transmission_per_hit = std::clamp(p_transmission_per_hit, 0.05f, 1.0f);
    occluders_.push_back(std::move(entry));
}

void AudioDOD::remove_occluder_mesh(uint64_t p_id) noexcept {
    occluders_.erase(
        std::remove_if(
            occluders_.begin(),
            occluders_.end(),
            [p_id](const AudioOccluderMeshDOD &p_occ) { return p_occ.id == p_id; }
        ),
        occluders_.end()
    );
}

void AudioDOD::clear_occluders() noexcept {
    occluders_.clear();
}

uint32_t AudioDOD::get_total_occluder_triangles() const noexcept {
    uint32_t total = 0u;
    for (const AudioOccluderMeshDOD &occ : occluders_) {
        total += static_cast<uint32_t>(occ.triangle_count());
    }
    return total;
}

void AudioDOD::evaluate_occlusion_segment(
    const float p_listener[3],
    const float p_emitter[3],
    float p_override_transmission_per_hit,
    uint32_t p_max_hits,
    uint32_t &r_hit_count,
    float &r_transmission,
    float &r_lpf_hz
) const noexcept {
    r_hit_count    = 0u;
    r_transmission = 1.0f;
    r_lpf_hz       = 20000.0f;

    if (occluders_.empty() || !p_listener || !p_emitter) {
        return;
    }

    const uint32_t hit_cap = (p_max_hits > 0u) ? p_max_hits : 8u;
    for (const AudioOccluderMeshDOD &occ : occluders_) {
        if (occ.verts_xyz3.size() < 9u || r_hit_count >= hit_cap) {
            continue;
        }
        const float tx_per_hit = (p_override_transmission_per_hit > 0.0f)
            ? p_override_transmission_per_hit
            : occ.transmission_per_hit;
        const uint32_t remaining = hit_cap - r_hit_count;
        uint32_t mesh_hits = 0u;
        float mesh_tx      = 1.0f;
        float mesh_lpf     = 20000.0f;
        core::audio::evaluate_mesh_acoustic_occlusion_single(
            p_listener,
            p_emitter,
            occ.verts_xyz3.data(),
            occ.verts_xyz3.size() / 3u,
            occ.indices_u32.empty() ? nullptr : occ.indices_u32.data(),
            occ.indices_u32.size(),
            tx_per_hit,
            remaining,
            mesh_hits,
            mesh_tx,
            mesh_lpf
        );
        if (mesh_hits > 0u) {
            r_hit_count    += mesh_hits;
            r_transmission *= mesh_tx;
            r_lpf_hz        = std::min(r_lpf_hz, mesh_lpf);
        }
    }
    r_transmission = std::clamp(r_transmission, 0.01f, 1.0f);
    if (r_hit_count > 0u) {
        r_lpf_hz = std::clamp(800.0f + 19200.0f * r_transmission, 600.0f, 20000.0f);
    }
}

void AudioDOD::evaluate_occlusion_batch(
    const float p_listener[3],
    const float *p_emitter_positions_xyz3,
    size_t p_emitter_count,
    float p_override_transmission_per_hit,
    uint32_t p_max_hits,
    uint32_t *r_hit_counts,
    float *r_transmissions,
    float *r_lpf_hz
) const noexcept {
    if (!p_listener || !p_emitter_positions_xyz3 || p_emitter_count == 0u) {
        return;
    }
    for (size_t i = 0; i < p_emitter_count; ++i) {
        uint32_t hits = 0u;
        float tx = 1.0f;
        float lpf = 20000.0f;
        evaluate_occlusion_segment(
            p_listener,
            p_emitter_positions_xyz3 + i * 3u,
            p_override_transmission_per_hit,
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

void AudioDOD::evaluate_spatial_batch() {
    const size_t n = emitter_inputs_.size();
    emitter_outputs_.resize(n);
    if (n == 0u) {
        return;
    }
    core::audio::evaluate_spatial_audio_batch(
        listener_,
        emitter_inputs_.data(),
        emitter_outputs_.data(),
        n
    );
}

uint32_t AudioDOD::update_spectrum_and_onsets(const float *p_raw_bands, size_t p_count) {
    if (!p_raw_bands || p_count == 0u) {
        spectrum_bands_.clear();
        spectrum_envelopes_.clear();
        spectrum_onsets_.clear();
        return 0u;
    }
    if (spectrum_bands_.size() != p_count) {
        spectrum_bands_.assign(p_count, 0.0f);
        spectrum_envelopes_.assign(p_count, 0.0f);
        spectrum_onsets_.assign(p_count, 0u);
    }
    return core::audio::smooth_spectrum_and_detect_onsets_batch(
        spectrum_cfg_,
        p_raw_bands,
        spectrum_bands_.data(),
        spectrum_envelopes_.data(),
        spectrum_onsets_.data(),
        p_count
    );
}

} // namespace ideam::godot_ext
