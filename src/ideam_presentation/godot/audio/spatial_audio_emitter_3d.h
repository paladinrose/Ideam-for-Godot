#pragma once

/**
 * @file spatial_audio_emitter_3d.h
 * @brief DOD-coordinated 3D spatial emitter (`SpatialAudioEmitter3D`) driving an
 *        `AudioStreamPlayer3D` with batch distance attenuation, Doppler pitch shift,
 *        air-absorption LPF cutoff, and acoustic occlusion.
 *
 * @note Thread-safety: Scene-tree node operations and `AudioStreamPlayer3D` writes must
 *       run on the Godot main thread.
 */

#include "export.h"
#include "core/audio/audio_common.h"

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_player3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief 3D audio emitter node coordinated in contiguous batches by `DataOrientedAudio`.
 */
class IDEAM_PRESENTATION_API SpatialAudioEmitter3D : public godot::Node3D {
    GDCLASS(SpatialAudioEmitter3D, godot::Node3D)

private:
    bool enabled_                = true;
    godot::Ref<godot::AudioStream> stream_;
    godot::StringName bus_       = godot::StringName("Master");
    bool autoplay_               = false;
    float base_volume_db_        = 0.0f;
    float base_pitch_scale_      = 1.0f;
    float unit_distance_         = 2.0f;
    float max_distance_          = 100.0f;
    bool doppler_enabled_        = true;
    bool occlusion_enabled_      = true;
    bool air_absorption_enabled_ = true;
    godot::NodePath player_3d_path_;

    godot::ObjectID internal_player_id_;
    godot::Vector3 prev_world_pos_;
    bool has_prev_pos_ = false;
    core::AudioSpatialEvalPOD last_eval_{};

    [[nodiscard]] godot::AudioStreamPlayer3D *_resolve_or_create_player();
    void _sync_player_config(godot::AudioStreamPlayer3D *p_player);

protected:
    static void _bind_methods();

public:
    SpatialAudioEmitter3D() = default;
    ~SpatialAudioEmitter3D() override = default;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;

    void set_enabled(bool p_enabled);
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    void set_stream(const godot::Ref<godot::AudioStream> &p_stream);
    [[nodiscard]] godot::Ref<godot::AudioStream> get_stream() const { return stream_; }

    void set_bus(const godot::StringName &p_bus);
    [[nodiscard]] godot::StringName get_bus() const { return bus_; }

    void set_autoplay(bool p_autoplay);
    [[nodiscard]] bool get_autoplay() const noexcept { return autoplay_; }

    void set_base_volume_db(float p_db);
    [[nodiscard]] float get_base_volume_db() const noexcept { return base_volume_db_; }

    void set_base_pitch_scale(float p_pitch);
    [[nodiscard]] float get_base_pitch_scale() const noexcept { return base_pitch_scale_; }

    void set_unit_distance(float p_dist);
    [[nodiscard]] float get_unit_distance() const noexcept { return unit_distance_; }

    void set_max_distance(float p_dist);
    [[nodiscard]] float get_max_distance() const noexcept { return max_distance_; }

    void set_doppler_enabled(bool p_enabled);
    [[nodiscard]] bool is_doppler_enabled() const noexcept { return doppler_enabled_; }

    void set_occlusion_enabled(bool p_enabled);
    [[nodiscard]] bool is_occlusion_enabled() const noexcept { return occlusion_enabled_; }

    void set_air_absorption_enabled(bool p_enabled);
    [[nodiscard]] bool is_air_absorption_enabled() const noexcept { return air_absorption_enabled_; }

    void set_player_3d_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_player_3d_path() const { return player_3d_path_; }

    void play(float p_from_position = 0.0f);
    void stop();
    [[nodiscard]] bool is_playing() const;

    /** @brief Returns the latest DOD evaluation (`gain_linear`, `gain_db`, `pitch_scale`, `pan`, `lpf_hz`, `distance`, `occlusion_transmission`, `occluded_hits`). */
    [[nodiscard]] godot::Dictionary get_last_eval() const;

    /** @brief Builds a contiguous `AudioEmitterStatePOD` using world transform and finite-difference velocity. */
    [[nodiscard]] core::AudioEmitterStatePOD build_emitter_state(float p_delta);

    /** @brief Applies batch-evaluated `AudioSpatialEvalPOD` results to the target `AudioStreamPlayer3D`. */
    void apply_spatial_eval(const core::AudioSpatialEvalPOD &p_eval);
};

} // namespace ideam::godot_ext
