#include "godot/audio/spatial_audio_emitter_3d.h"

#include "godot/audio/data_oriented_audio.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

void SpatialAudioEmitter3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &SpatialAudioEmitter3D::set_enabled);
    ClassDB::bind_method(D_METHOD("is_enabled"), &SpatialAudioEmitter3D::is_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");

    ClassDB::bind_method(D_METHOD("set_stream", "stream"), &SpatialAudioEmitter3D::set_stream);
    ClassDB::bind_method(D_METHOD("get_stream"), &SpatialAudioEmitter3D::get_stream);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "stream", PROPERTY_HINT_RESOURCE_TYPE, "AudioStream"), "set_stream", "get_stream");

    ClassDB::bind_method(D_METHOD("set_bus", "bus"), &SpatialAudioEmitter3D::set_bus);
    ClassDB::bind_method(D_METHOD("get_bus"), &SpatialAudioEmitter3D::get_bus);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "bus"), "set_bus", "get_bus");

    ClassDB::bind_method(D_METHOD("set_autoplay", "autoplay"), &SpatialAudioEmitter3D::set_autoplay);
    ClassDB::bind_method(D_METHOD("get_autoplay"), &SpatialAudioEmitter3D::get_autoplay);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "autoplay"), "set_autoplay", "get_autoplay");

    ClassDB::bind_method(D_METHOD("set_base_volume_db", "volume_db"), &SpatialAudioEmitter3D::set_base_volume_db);
    ClassDB::bind_method(D_METHOD("get_base_volume_db"), &SpatialAudioEmitter3D::get_base_volume_db);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "base_volume_db", PROPERTY_HINT_RANGE, "-80.0,24.0,0.1"), "set_base_volume_db", "get_base_volume_db");

    ClassDB::bind_method(D_METHOD("set_base_pitch_scale", "pitch_scale"), &SpatialAudioEmitter3D::set_base_pitch_scale);
    ClassDB::bind_method(D_METHOD("get_base_pitch_scale"), &SpatialAudioEmitter3D::get_base_pitch_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "base_pitch_scale", PROPERTY_HINT_RANGE, "0.05,4.0,0.01"), "set_base_pitch_scale", "get_base_pitch_scale");

    ClassDB::bind_method(D_METHOD("set_unit_distance", "unit_distance"), &SpatialAudioEmitter3D::set_unit_distance);
    ClassDB::bind_method(D_METHOD("get_unit_distance"), &SpatialAudioEmitter3D::get_unit_distance);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "unit_distance", PROPERTY_HINT_RANGE, "0.1,100.0,0.1,or_greater"), "set_unit_distance", "get_unit_distance");

    ClassDB::bind_method(D_METHOD("set_max_distance", "max_distance"), &SpatialAudioEmitter3D::set_max_distance);
    ClassDB::bind_method(D_METHOD("get_max_distance"), &SpatialAudioEmitter3D::get_max_distance);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_distance", PROPERTY_HINT_RANGE, "0.5,1000.0,0.5,or_greater"), "set_max_distance", "get_max_distance");

    ClassDB::bind_method(D_METHOD("set_doppler_enabled", "enabled"), &SpatialAudioEmitter3D::set_doppler_enabled);
    ClassDB::bind_method(D_METHOD("is_doppler_enabled"), &SpatialAudioEmitter3D::is_doppler_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "doppler_enabled"), "set_doppler_enabled", "is_doppler_enabled");

    ClassDB::bind_method(D_METHOD("set_occlusion_enabled", "enabled"), &SpatialAudioEmitter3D::set_occlusion_enabled);
    ClassDB::bind_method(D_METHOD("is_occlusion_enabled"), &SpatialAudioEmitter3D::is_occlusion_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "occlusion_enabled"), "set_occlusion_enabled", "is_occlusion_enabled");

    ClassDB::bind_method(D_METHOD("set_air_absorption_enabled", "enabled"), &SpatialAudioEmitter3D::set_air_absorption_enabled);
    ClassDB::bind_method(D_METHOD("is_air_absorption_enabled"), &SpatialAudioEmitter3D::is_air_absorption_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "air_absorption_enabled"), "set_air_absorption_enabled", "is_air_absorption_enabled");

    ClassDB::bind_method(D_METHOD("set_player_3d_path", "path"), &SpatialAudioEmitter3D::set_player_3d_path);
    ClassDB::bind_method(D_METHOD("get_player_3d_path"), &SpatialAudioEmitter3D::get_player_3d_path);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "player_3d_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "AudioStreamPlayer3D"),
        "set_player_3d_path",
        "get_player_3d_path"
    );

    ClassDB::bind_method(D_METHOD("play", "from_position"), &SpatialAudioEmitter3D::play, DEFVAL(0.0f));
    ClassDB::bind_method(D_METHOD("stop"), &SpatialAudioEmitter3D::stop);
    ClassDB::bind_method(D_METHOD("is_playing"), &SpatialAudioEmitter3D::is_playing);
    ClassDB::bind_method(D_METHOD("get_last_eval"), &SpatialAudioEmitter3D::get_last_eval);
}

void SpatialAudioEmitter3D::_enter_tree() {
    has_prev_pos_ = false;
    if (DataOrientedAudio *coord = DataOrientedAudio::get_active_coordinator()) {
        coord->register_spatial_emitter(this);
    }
}

void SpatialAudioEmitter3D::_exit_tree() {
    if (DataOrientedAudio *coord = DataOrientedAudio::get_active_coordinator()) {
        coord->unregister_spatial_emitter(this);
    }
}

void SpatialAudioEmitter3D::_ready() {
    if (godot::AudioStreamPlayer3D *p = _resolve_or_create_player()) {
        _sync_player_config(p);
        if (autoplay_ && !godot::Engine::get_singleton()->is_editor_hint() && stream_.is_valid()) {
            p->play(0.0f);
        }
    }
}

godot::AudioStreamPlayer3D *SpatialAudioEmitter3D::_resolve_or_create_player() {
    if (!player_3d_path_.is_empty() && is_inside_tree()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer3D>(get_node_or_null(player_3d_path_))) {
            return p;
        }
    }
    if (internal_player_id_.is_valid()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer3D>(godot::ObjectDB::get_instance(internal_player_id_))) {
            return p;
        }
    }
    if (!is_inside_tree()) {
        return nullptr;
    }
    auto *created = memnew(godot::AudioStreamPlayer3D);
    created->set_name("__SpatialEmitterPlayer3D");
    add_child(created);
    internal_player_id_ = godot::ObjectID(created->get_instance_id());
    return created;
}

void SpatialAudioEmitter3D::_sync_player_config(godot::AudioStreamPlayer3D *p_player) {
    if (!p_player) {
        return;
    }
    if (stream_.is_valid() && p_player->get_stream() != stream_) {
        p_player->set_stream(stream_);
    }
    p_player->set_bus(bus_);
    p_player->set_unit_size(unit_distance_);
    p_player->set_max_distance(max_distance_);
}

void SpatialAudioEmitter3D::set_enabled(bool p_enabled) {
    enabled_ = p_enabled;
}

void SpatialAudioEmitter3D::set_stream(const godot::Ref<godot::AudioStream> &p_stream) {
    stream_ = p_stream;
    if (is_inside_tree()) {
        _sync_player_config(_resolve_or_create_player());
    }
}

void SpatialAudioEmitter3D::set_bus(const godot::StringName &p_bus) {
    bus_ = p_bus;
    if (is_inside_tree()) {
        _sync_player_config(_resolve_or_create_player());
    }
}

void SpatialAudioEmitter3D::set_autoplay(bool p_autoplay) {
    autoplay_ = p_autoplay;
}

void SpatialAudioEmitter3D::set_base_volume_db(float p_db) {
    base_volume_db_ = std::clamp(p_db, -80.0f, 24.0f);
}

void SpatialAudioEmitter3D::set_base_pitch_scale(float p_pitch) {
    base_pitch_scale_ = std::max(0.05f, p_pitch);
}

void SpatialAudioEmitter3D::set_unit_distance(float p_dist) {
    unit_distance_ = std::max(0.1f, p_dist);
}

void SpatialAudioEmitter3D::set_max_distance(float p_dist) {
    max_distance_ = std::max(unit_distance_ + 0.1f, p_dist);
}

void SpatialAudioEmitter3D::set_doppler_enabled(bool p_enabled) {
    doppler_enabled_ = p_enabled;
}

void SpatialAudioEmitter3D::set_occlusion_enabled(bool p_enabled) {
    occlusion_enabled_ = p_enabled;
}

void SpatialAudioEmitter3D::set_air_absorption_enabled(bool p_enabled) {
    air_absorption_enabled_ = p_enabled;
}

void SpatialAudioEmitter3D::set_player_3d_path(const godot::NodePath &p_path) {
    player_3d_path_ = p_path;
}

void SpatialAudioEmitter3D::play(float p_from_position) {
    if (godot::AudioStreamPlayer3D *p = _resolve_or_create_player()) {
        _sync_player_config(p);
        p->play(std::max(0.0f, p_from_position));
    }
}

void SpatialAudioEmitter3D::stop() {
    if (godot::AudioStreamPlayer3D *p = _resolve_or_create_player()) {
        p->stop();
    }
}

bool SpatialAudioEmitter3D::is_playing() const {
    if (!player_3d_path_.is_empty() && is_inside_tree()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer3D>(get_node_or_null(player_3d_path_))) {
            return p->is_playing();
        }
    }
    if (internal_player_id_.is_valid()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer3D>(godot::ObjectDB::get_instance(internal_player_id_))) {
            return p->is_playing();
        }
    }
    return false;
}

godot::Dictionary SpatialAudioEmitter3D::get_last_eval() const {
    godot::Dictionary d;
    d["gain_linear"]            = last_eval_.gain_linear;
    d["gain_db"]                = last_eval_.gain_db;
    d["pitch_scale"]            = last_eval_.pitch_scale;
    d["pan"]                    = last_eval_.pan;
    d["lpf_hz"]                 = last_eval_.lpf_hz;
    d["distance"]               = last_eval_.distance;
    d["occlusion_transmission"] = last_eval_.occlusion_transmission;
    d["occluded_hits"]          = last_eval_.occluded_hits;
    return d;
}

core::AudioEmitterStatePOD SpatialAudioEmitter3D::build_emitter_state(float p_delta) {
    core::AudioEmitterStatePOD state{};
    const godot::Vector3 world_pos = is_inside_tree() ? get_global_position() : get_position();

    godot::Vector3 vel;
    if (has_prev_pos_ && p_delta > 1e-5f) {
        vel = (world_pos - prev_world_pos_) / p_delta;
    }
    prev_world_pos_ = world_pos;
    has_prev_pos_   = true;

    state.position[0] = static_cast<float>(world_pos.x);
    state.position[1] = static_cast<float>(world_pos.y);
    state.position[2] = static_cast<float>(world_pos.z);

    state.velocity[0] = static_cast<float>(vel.x);
    state.velocity[1] = static_cast<float>(vel.y);
    state.velocity[2] = static_cast<float>(vel.z);

    state.unit_distance          = unit_distance_;
    state.max_distance           = max_distance_;
    state.base_volume_db         = base_volume_db_;
    state.base_pitch_scale       = base_pitch_scale_;
    state.occlusion_transmission = 1.0f;
    state.occlusion_lpf_hz       = 20000.0f;

    uint32_t flags = 0u;
    if (enabled_) flags |= core::audio_emitter_flags::ENABLED;
    if (doppler_enabled_) flags |= core::audio_emitter_flags::DOPPLER_ENABLED;
    if (occlusion_enabled_) flags |= core::audio_emitter_flags::OCCLUSION_ENABLED;
    if (air_absorption_enabled_) flags |= core::audio_emitter_flags::AIR_ABSORPTION;
    if (is_playing()) flags |= core::audio_emitter_flags::ACTIVE_VOICE;
    state.flags = flags;

    return state;
}

void SpatialAudioEmitter3D::apply_spatial_eval(const core::AudioSpatialEvalPOD &p_eval) {
    last_eval_ = p_eval;
    if (godot::AudioStreamPlayer3D *p = _resolve_or_create_player()) {
        p->set_volume_db(std::clamp(p_eval.gain_db, -80.0f, 24.0f));
        p->set_pitch_scale(std::clamp(p_eval.pitch_scale, 0.05f, 4.0f));
        p->set_attenuation_filter_cutoff_hz(std::clamp(p_eval.lpf_hz, 200.0f, 20500.0f));
    }
}

} // namespace ideam::godot_ext
