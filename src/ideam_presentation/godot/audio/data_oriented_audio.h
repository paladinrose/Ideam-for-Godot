#pragma once

/**
 * @file data_oriented_audio.h
 * @brief SceneTree DOD audio coordinator (`DataOrientedAudio`) unifying `AudioStreamManager`
 *        fades, batch 3D spatial attenuation/Doppler, mesh acoustic occlusion, spectrum/onset
 *        capture, and neutral `ToolRegistry` hooks (`"ideam.audio.cymatics_bridge"`,
 *        `"ideam.audio.mesh_occlusion"`, `"ideam.audio.query"`).
 *
 * @note Thread-safety: SceneTree coordination and `AudioServer` queries must run on the
 *       Godot main thread.
 */

#include "export.h"
#include "core/audio/audio_common.h"
#include "godot/audio/audio_dod.h"

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

class AudioOccluderMesh3D;
class AudioStreamManager;
class SpatialAudioEmitter3D;

/**
 * @brief SceneTree DOD audio coordinator for spatial emitters, occluders, spectrum analysis, and cymatics hooks.
 */
class IDEAM_PRESENTATION_API DataOrientedAudio : public godot::Node {
    GDCLASS(DataOrientedAudio, godot::Node)

public:
    enum OcclusionMode {
        OCCLUSION_DISABLED      = 0,
        OCCLUSION_MESH_RAYCAST  = 1,
        OCCLUSION_REGISTRY_HOOK = 2
    };

private:
    static godot::ObjectID active_singleton_id_;

    bool auto_process_                 = true;
    godot::NodePath listener_node_path_;
    float speed_of_sound_              = 343.0f;
    float doppler_scale_               = 1.0f;
    int32_t occlusion_mode_            = OCCLUSION_MESH_RAYCAST;
    float occlusion_transmission_      = 0.45f;
    int32_t max_occlusion_hits_        = 4;
    bool enable_spectrum_capture_      = true;
    godot::StringName spectrum_bus_    = godot::StringName("Master");
    int32_t spectrum_effect_index_     = -1;
    int32_t spectrum_band_count_       = 32;
    float spectrum_min_hz_             = 20.0f;
    float spectrum_max_hz_             = 16000.0f;
    float onset_peak_threshold_        = 0.35f;
    float onset_flux_threshold_        = 0.12f;

    AudioDOD dod_;
    std::vector<godot::ObjectID> registered_manager_ids_;
    std::vector<godot::ObjectID> registered_emitter_ids_;
    std::vector<godot::ObjectID> registered_occluder_ids_;

    godot::Vector3 prev_listener_pos_;
    bool has_prev_listener_pos_ = false;
    bool is_ready_              = false;

    void _prune_stale_ids();
    void _resolve_listener_pose(godot::Vector3 &r_pos, godot::Vector3 &r_right, godot::Vector3 &r_forward) const;

protected:
    static void _bind_methods();

public:
    DataOrientedAudio() = default;
    ~DataOrientedAudio() override;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;
    void _process(double p_delta) override;

    /** @brief Returns the active SceneTree `DataOrientedAudio` coordinator, or `nullptr`. */
    [[nodiscard]] static DataOrientedAudio *get_active_coordinator() noexcept;

    /**
     * @brief Samples log-spaced FFT band magnitudes from `AudioServer` on `p_bus_name`
     *        (scanning for an `AudioEffectSpectrumAnalyzerInstance` when `p_effect_index < 0`,
     *        falling back to bus peak amplitude if none is present).
     */
    [[nodiscard]] static godot::PackedFloat32Array sample_audio_server_fft_peaks(
        const godot::StringName &p_bus_name = godot::StringName("Master"),
        int32_t p_band_count = 4,
        float p_min_hz = 20.0f,
        float p_max_hz = 16000.0f,
        int32_t p_effect_index = -1
    );

    void set_auto_process(bool p_enabled);
    [[nodiscard]] bool get_auto_process() const noexcept { return auto_process_; }

    void set_listener_node_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_listener_node_path() const { return listener_node_path_; }

    void set_speed_of_sound(float p_speed);
    [[nodiscard]] float get_speed_of_sound() const noexcept { return speed_of_sound_; }

    void set_doppler_scale(float p_scale);
    [[nodiscard]] float get_doppler_scale() const noexcept { return doppler_scale_; }

    void set_occlusion_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_occlusion_mode() const noexcept { return occlusion_mode_; }

    void set_occlusion_transmission(float p_tx);
    [[nodiscard]] float get_occlusion_transmission() const noexcept { return occlusion_transmission_; }

    void set_max_occlusion_hits(int32_t p_hits);
    [[nodiscard]] int32_t get_max_occlusion_hits() const noexcept { return max_occlusion_hits_; }

    void set_enable_spectrum_capture(bool p_enable);
    [[nodiscard]] bool get_enable_spectrum_capture() const noexcept { return enable_spectrum_capture_; }

    void set_spectrum_bus(const godot::StringName &p_bus);
    [[nodiscard]] godot::StringName get_spectrum_bus() const { return spectrum_bus_; }

    void set_spectrum_effect_index(int32_t p_idx);
    [[nodiscard]] int32_t get_spectrum_effect_index() const noexcept { return spectrum_effect_index_; }

    void set_spectrum_band_count(int32_t p_count);
    [[nodiscard]] int32_t get_spectrum_band_count() const noexcept { return spectrum_band_count_; }

    void set_spectrum_min_hz(float p_hz);
    [[nodiscard]] float get_spectrum_min_hz() const noexcept { return spectrum_min_hz_; }

    void set_spectrum_max_hz(float p_hz);
    [[nodiscard]] float get_spectrum_max_hz() const noexcept { return spectrum_max_hz_; }

    void set_onset_peak_threshold(float p_thresh);
    [[nodiscard]] float get_onset_peak_threshold() const noexcept { return onset_peak_threshold_; }

    void set_onset_flux_threshold(float p_thresh);
    [[nodiscard]] float get_onset_flux_threshold() const noexcept { return onset_flux_threshold_; }

    bool register_stream_manager(AudioStreamManager *p_mgr);
    void unregister_stream_manager(AudioStreamManager *p_mgr);

    bool register_spatial_emitter(SpatialAudioEmitter3D *p_emitter);
    void unregister_spatial_emitter(SpatialAudioEmitter3D *p_emitter);

    bool register_occluder_mesh(AudioOccluderMesh3D *p_occ);
    void unregister_occluder_mesh(AudioOccluderMesh3D *p_occ);

    /** @brief Batch-steps registered stream managers, spatial emitters, occlusion, and spectrum capture over `p_delta`. */
    int32_t step_batch(float p_delta);

    /** @brief Captures and smooths live FFT spectrum bands and updates onset transient flags. */
    godot::PackedFloat32Array capture_spectrum_bands();

    /** @brief `IdeamCymatics` `"get_fft_peaks"` handler: returns `p_band_count` peak bands for `p_bus_name`. */
    [[nodiscard]] godot::PackedFloat32Array query_fft_peaks(
        const godot::StringName &p_bus_name = godot::StringName("Master"),
        int32_t p_band_count = 4
    );

    /** @brief `IdeamCymatics` `"playlist_activated"` handler: crossfades track across registered `AudioStreamManager`(s). */
    bool handle_cymatics_playlist_activated(
        const godot::StringName &p_playlist_id,
        const godot::Ref<godot::AudioStream> &p_track,
        float p_crossfade_sec = 1.5f,
        int32_t p_zone_priority = 0
    );

    /** @brief Evaluates acoustic mesh occlusion along `[p_listener, p_emitter]`. */
    [[nodiscard]] godot::Dictionary evaluate_mesh_occlusion_segment(
        const godot::Vector3 &p_listener,
        const godot::Vector3 &p_emitter,
        float p_transmission_per_hit = -1.0f,
        int32_t p_max_hits = -1
    ) const;

    /** @brief Evaluates acoustic mesh occlusion transmissions for a batch of 3D emitter positions. */
    [[nodiscard]] godot::PackedFloat32Array evaluate_mesh_occlusion_batch(
        const godot::Vector3 &p_listener,
        const godot::PackedVector3Array &p_emitters
    ) const;

    [[nodiscard]] godot::PackedFloat32Array get_spectrum_bands() const;
    [[nodiscard]] godot::PackedByteArray get_onset_flags() const;
    [[nodiscard]] godot::Dictionary get_telemetry();

    [[nodiscard]] AudioDOD &dod_mut() noexcept { return dod_; }
    [[nodiscard]] const AudioDOD &get_dod() const noexcept { return dod_; }
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::DataOrientedAudio::OcclusionMode);
