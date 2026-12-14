#include "godot/audio/audio_stream_manager.h"

#include "core/audio/audio_ops.h"
#include "godot/audio/data_oriented_audio.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/array.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] uint32_t fnv1a_hash_str(const std::string &p_str) noexcept {
    uint32_t h = 2166136261u;
    for (unsigned char c : p_str) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}

template <typename T_Player>
int32_t find_or_allocate_player(
    AudioStreamManager *p_owner,
    godot::Node *p_parent,
    std::vector<godot::ObjectID> &r_pool,
    int32_t p_max_players,
    bool p_reset_pos_3d = false
) {
    for (size_t i = 0; i < r_pool.size(); ++i) {
        if (auto *pl = godot::Object::cast_to<T_Player>(godot::ObjectDB::get_instance(r_pool[i]))) {
            if (!pl->is_playing()) {
                return static_cast<int32_t>(i);
            }
        }
    }

    const int32_t next_idx = static_cast<int32_t>(r_pool.size());
    if (p_max_players == 0 || next_idx < p_max_players) {
        T_Player *created = memnew(T_Player);
        if (p_parent && p_parent != p_owner) {
            p_parent->add_child(created);
            if constexpr (std::is_same_v<T_Player, godot::AudioStreamPlayer3D>) {
                if (p_reset_pos_3d) {
                    created->set_position(godot::Vector3(0.0f, 0.0f, 0.0f));
                }
            }
        } else {
            p_owner->add_child(created);
        }
        r_pool.push_back(godot::ObjectID(created->get_instance_id()));
        return next_idx;
    }

    return -1;
}

} // namespace

void AudioStreamManager::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_audio_playlists", "playlists"), &AudioStreamManager::set_audio_playlists);
    ClassDB::bind_method(D_METHOD("get_audio_playlists"), &AudioStreamManager::get_audio_playlists);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "audio_playlists", PROPERTY_HINT_ARRAY_TYPE, "AudioStreamPlaylist"),
        "set_audio_playlists",
        "get_audio_playlists"
    );

    ClassDB::bind_method(D_METHOD("set_playback_types", "types"), &AudioStreamManager::set_playback_types);
    ClassDB::bind_method(D_METHOD("get_playback_types"), &AudioStreamManager::get_playback_types);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_INT32_ARRAY, "playback_types"), "set_playback_types", "get_playback_types");

    ClassDB::bind_method(D_METHOD("set_stream_busses", "busses"), &AudioStreamManager::set_stream_busses);
    ClassDB::bind_method(D_METHOD("get_stream_busses"), &AudioStreamManager::get_stream_busses);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "stream_busses"), "set_stream_busses", "get_stream_busses");

    ClassDB::bind_method(D_METHOD("set_max_players_per_type", "max_players"), &AudioStreamManager::set_max_players_per_type);
    ClassDB::bind_method(D_METHOD("get_max_players_per_type"), &AudioStreamManager::get_max_players_per_type);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "max_players_per_type", PROPERTY_HINT_RANGE, "0,512,1,or_greater"),
        "set_max_players_per_type",
        "get_max_players_per_type"
    );

    ClassDB::bind_method(D_METHOD("set_audio_stream_player_target", "target"), &AudioStreamManager::set_audio_stream_player_target);
    ClassDB::bind_method(D_METHOD("get_audio_stream_player_target"), &AudioStreamManager::get_audio_stream_player_target);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "audio_stream_player_target"), "set_audio_stream_player_target", "get_audio_stream_player_target");

    ClassDB::bind_method(D_METHOD("set_audio_stream_player_2d_target", "target"), &AudioStreamManager::set_audio_stream_player_2d_target);
    ClassDB::bind_method(D_METHOD("get_audio_stream_player_2d_target"), &AudioStreamManager::get_audio_stream_player_2d_target);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "audio_stream_player_2d_target", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node2D"),
        "set_audio_stream_player_2d_target",
        "get_audio_stream_player_2d_target"
    );

    ClassDB::bind_method(D_METHOD("set_audio_stream_player_3d_target", "target"), &AudioStreamManager::set_audio_stream_player_3d_target);
    ClassDB::bind_method(D_METHOD("get_audio_stream_player_3d_target"), &AudioStreamManager::get_audio_stream_player_3d_target);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "audio_stream_player_3d_target", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"),
        "set_audio_stream_player_3d_target",
        "get_audio_stream_player_3d_target"
    );

    ClassDB::bind_method(D_METHOD("set_complex_playback", "complex_playback"), &AudioStreamManager::set_complex_playback);
    ClassDB::bind_method(D_METHOD("get_complex_playback"), &AudioStreamManager::get_complex_playback);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "complex_playback"), "set_complex_playback", "get_complex_playback");

    ClassDB::bind_method(D_METHOD("set_auto_process_fades", "auto_process"), &AudioStreamManager::set_auto_process_fades);
    ClassDB::bind_method(D_METHOD("get_auto_process_fades"), &AudioStreamManager::get_auto_process_fades);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_process_fades"), "set_auto_process_fades", "get_auto_process_fades");

    ClassDB::bind_method(D_METHOD("set_default_music_bus", "bus"), &AudioStreamManager::set_default_music_bus);
    ClassDB::bind_method(D_METHOD("get_default_music_bus"), &AudioStreamManager::get_default_music_bus);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "default_music_bus"), "set_default_music_bus", "get_default_music_bus");

    ClassDB::bind_method(
        D_METHOD("fade_player", "player_type", "player_id", "fade_to_db", "duration", "stop_on_complete", "curve"),
        &AudioStreamManager::fade_player,
        DEFVAL(false),
        DEFVAL(static_cast<int32_t>(core::AudioFadeCurve::LOGARITHMIC_DB))
    );
    ClassDB::bind_method(D_METHOD("step_fades", "delta"), &AudioStreamManager::step_fades);
    ClassDB::bind_method(
        D_METHOD("play_playlist", "playlist_id", "stream_id", "from_playback_position"),
        &AudioStreamManager::play_playlist,
        DEFVAL(-1),
        DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("play_stream", "stream", "bus", "volume_db", "pitch_scale", "from_position"),
        &AudioStreamManager::play_stream,
        DEFVAL(StringName("Master")),
        DEFVAL(0.0f),
        DEFVAL(1.0f),
        DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("play_stream_at_2d", "stream", "position", "bus", "volume_db", "pitch_scale", "from_position"),
        &AudioStreamManager::play_stream_at_2d,
        DEFVAL(StringName("Master")),
        DEFVAL(0.0f),
        DEFVAL(1.0f),
        DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("play_stream_at_3d", "stream", "position", "bus", "volume_db", "pitch_scale", "from_position"),
        &AudioStreamManager::play_stream_at_3d,
        DEFVAL(StringName("Master")),
        DEFVAL(0.0f),
        DEFVAL(1.0f),
        DEFVAL(0.0f)
    );
    ClassDB::bind_method(D_METHOD("stop_player", "player_type", "player_id"), &AudioStreamManager::stop_player);
    ClassDB::bind_method(D_METHOD("stop_all_players"), &AudioStreamManager::stop_all_players);
    ClassDB::bind_method(D_METHOD("get_player", "player_type", "player_id"), &AudioStreamManager::get_player);
    ClassDB::bind_method(D_METHOD("get_available_stream_player"), &AudioStreamManager::get_available_stream_player);
    ClassDB::bind_method(D_METHOD("get_available_stream_player_2d"), &AudioStreamManager::get_available_stream_player_2d);
    ClassDB::bind_method(D_METHOD("get_available_stream_player_3d"), &AudioStreamManager::get_available_stream_player_3d);
    ClassDB::bind_method(D_METHOD("start_complex_playback", "playback_key"), &AudioStreamManager::start_complex_playback);
    ClassDB::bind_method(
        D_METHOD("stop_complex_playback", "playback_key", "fade_out_sec"),
        &AudioStreamManager::stop_complex_playback,
        DEFVAL(0.0f)
    );
    ClassDB::bind_method(D_METHOD("is_complex_playback_active", "playback_key"), &AudioStreamManager::is_complex_playback_active);
    ClassDB::bind_method(
        D_METHOD("crossfade_music_track", "playlist_id", "track", "crossfade_sec", "zone_priority"),
        &AudioStreamManager::crossfade_music_track,
        DEFVAL(1.5f),
        DEFVAL(0)
    );
    ClassDB::bind_method(D_METHOD("get_active_player_counts"), &AudioStreamManager::get_active_player_counts);

    ADD_SIGNAL(MethodInfo(
        "player_started",
        PropertyInfo(Variant::INT, "player_type"),
        PropertyInfo(Variant::INT, "player_id")
    ));
    ADD_SIGNAL(MethodInfo(
        "fade_completed",
        PropertyInfo(Variant::INT, "player_type"),
        PropertyInfo(Variant::INT, "player_id"),
        PropertyInfo(Variant::FLOAT, "final_db")
    ));
    ADD_SIGNAL(MethodInfo(
        "complex_playback_started",
        PropertyInfo(Variant::STRING, "playback_key"),
        PropertyInfo(Variant::INT, "voice_count")
    ));
    ADD_SIGNAL(MethodInfo(
        "complex_playback_stopped",
        PropertyInfo(Variant::STRING, "playback_key")
    ));
    ADD_SIGNAL(MethodInfo(
        "music_track_crossfaded",
        PropertyInfo(Variant::STRING_NAME, "playlist_id"),
        PropertyInfo(Variant::INT, "player_id"),
        PropertyInfo(Variant::INT, "zone_priority")
    ));

    BIND_ENUM_CONSTANT(PLAYBACK_STREAM);
    BIND_ENUM_CONSTANT(PLAYBACK_STREAM_2D);
    BIND_ENUM_CONSTANT(PLAYBACK_STREAM_3D);
}

void AudioStreamManager::_enter_tree() {
    if (DataOrientedAudio *coord = DataOrientedAudio::get_active_coordinator()) {
        coord->register_stream_manager(this);
    }
    set_process(auto_process_fades_ && !godot::Engine::get_singleton()->is_editor_hint());
}

void AudioStreamManager::_exit_tree() {
    if (DataOrientedAudio *coord = DataOrientedAudio::get_active_coordinator()) {
        coord->unregister_stream_manager(this);
    }
}

void AudioStreamManager::_process(double p_delta) {
    if (!auto_process_fades_ || godot::Engine::get_singleton()->is_editor_hint()) {
        return;
    }
    if (!local_fades_.empty()) {
        (void)step_fades(static_cast<float>(p_delta));
    }
}

void AudioStreamManager::set_audio_playlists(const godot::TypedArray<godot::AudioStreamPlaylist> &p_playlists) {
    audio_playlists_ = p_playlists;
}

void AudioStreamManager::set_playback_types(const godot::PackedInt32Array &p_types) {
    playback_types_ = p_types;
}

void AudioStreamManager::set_stream_busses(const godot::PackedStringArray &p_busses) {
    stream_busses_ = p_busses;
}

void AudioStreamManager::set_max_players_per_type(int32_t p_max) {
    max_players_per_type_ = std::max<int32_t>(0, p_max);
}

void AudioStreamManager::set_audio_stream_player_target(const godot::NodePath &p_path) {
    audio_stream_player_target_ = p_path;
}

void AudioStreamManager::set_audio_stream_player_2d_target(const godot::NodePath &p_path) {
    audio_stream_player_2d_target_ = p_path;
}

void AudioStreamManager::set_audio_stream_player_3d_target(const godot::NodePath &p_path) {
    audio_stream_player_3d_target_ = p_path;
}

void AudioStreamManager::set_complex_playback(const godot::Dictionary &p_complex) {
    complex_playback_ = p_complex;
}

void AudioStreamManager::set_auto_process_fades(bool p_auto) {
    auto_process_fades_ = p_auto;
    if (is_inside_tree()) {
        set_process(auto_process_fades_ && !godot::Engine::get_singleton()->is_editor_hint());
    }
}

void AudioStreamManager::set_default_music_bus(const godot::StringName &p_bus) {
    default_music_bus_ = p_bus;
}

godot::Node *AudioStreamManager::_resolve_target_parent(PlaybackType p_type) const {
    if (!is_inside_tree()) {
        return const_cast<AudioStreamManager *>(this);
    }
    const godot::NodePath *path = nullptr;
    if (p_type == PLAYBACK_STREAM) {
        path = &audio_stream_player_target_;
    } else if (p_type == PLAYBACK_STREAM_2D) {
        path = &audio_stream_player_2d_target_;
    } else {
        path = &audio_stream_player_3d_target_;
    }
    if (path && !path->is_empty()) {
        if (godot::Node *n = get_node_or_null(*path)) {
            return n;
        }
    }
    return const_cast<AudioStreamManager *>(this);
}

void AudioStreamManager::_prune_stale_players() {
    auto clean_invalid = [](std::vector<godot::ObjectID> &r_vec) {
        for (godot::ObjectID &id : r_vec) {
            if (id.is_valid() && godot::ObjectDB::get_instance(id) == nullptr) {
                id = godot::ObjectID();
            }
        }
    };
    clean_invalid(stream_players_);
    clean_invalid(stream_players_2d_);
    clean_invalid(stream_players_3d_);
}

float AudioStreamManager::_get_player_volume_db(PlaybackType p_type, int32_t p_player_id) const {
    if (p_player_id < 0) {
        return 0.0f;
    }
    if (p_type == PLAYBACK_STREAM && static_cast<size_t>(p_player_id) < stream_players_.size()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer>(godot::ObjectDB::get_instance(stream_players_[p_player_id]))) {
            return p->get_volume_db();
        }
    } else if (p_type == PLAYBACK_STREAM_2D && static_cast<size_t>(p_player_id) < stream_players_2d_.size()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer2D>(godot::ObjectDB::get_instance(stream_players_2d_[p_player_id]))) {
            return p->get_volume_db();
        }
    } else if (p_type == PLAYBACK_STREAM_3D && static_cast<size_t>(p_player_id) < stream_players_3d_.size()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer3D>(godot::ObjectDB::get_instance(stream_players_3d_[p_player_id]))) {
            return p->get_volume_db();
        }
    }
    return 0.0f;
}

void AudioStreamManager::_apply_player_volume_db(PlaybackType p_type, int32_t p_player_id, float p_db) {
    if (p_player_id < 0) {
        return;
    }
    const float clamped = std::clamp(p_db, -80.0f, 24.0f);
    if (p_type == PLAYBACK_STREAM && static_cast<size_t>(p_player_id) < stream_players_.size()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer>(godot::ObjectDB::get_instance(stream_players_[p_player_id]))) {
            p->set_volume_db(clamped);
        }
    } else if (p_type == PLAYBACK_STREAM_2D && static_cast<size_t>(p_player_id) < stream_players_2d_.size()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer2D>(godot::ObjectDB::get_instance(stream_players_2d_[p_player_id]))) {
            p->set_volume_db(clamped);
        }
    } else if (p_type == PLAYBACK_STREAM_3D && static_cast<size_t>(p_player_id) < stream_players_3d_.size()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer3D>(godot::ObjectDB::get_instance(stream_players_3d_[p_player_id]))) {
            p->set_volume_db(clamped);
        }
    }
}

void AudioStreamManager::_stop_player_internal(PlaybackType p_type, int32_t p_player_id) {
    if (p_player_id < 0) {
        return;
    }
    if (p_type == PLAYBACK_STREAM && static_cast<size_t>(p_player_id) < stream_players_.size()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer>(godot::ObjectDB::get_instance(stream_players_[p_player_id]))) {
            p->stop();
        }
    } else if (p_type == PLAYBACK_STREAM_2D && static_cast<size_t>(p_player_id) < stream_players_2d_.size()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer2D>(godot::ObjectDB::get_instance(stream_players_2d_[p_player_id]))) {
            p->stop();
        }
    } else if (p_type == PLAYBACK_STREAM_3D && static_cast<size_t>(p_player_id) < stream_players_3d_.size()) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer3D>(godot::ObjectDB::get_instance(stream_players_3d_[p_player_id]))) {
            p->stop();
        }
    }
}

void AudioStreamManager::fade_player(
    int32_t p_player_type,
    int32_t p_player_id,
    float p_fade_to_db,
    float p_duration,
    bool p_stop_on_complete,
    int32_t p_curve
) {
    if (p_player_id < 0) {
        return;
    }
    const auto mode = static_cast<PlaybackType>(std::clamp<int32_t>(p_player_type, PLAYBACK_STREAM, PLAYBACK_STREAM_3D));
    const float start_db = _get_player_volume_db(mode, p_player_id);
    const float target_db = std::clamp(p_fade_to_db, -80.0f, 24.0f);

    if (p_duration <= 1e-4f) {
        _apply_player_volume_db(mode, p_player_id, target_db);
        if (p_stop_on_complete) {
            _stop_player_internal(mode, p_player_id);
        }
        emit_signal("fade_completed", static_cast<int32_t>(mode), p_player_id, target_db);
        return;
    }

    core::AudioFadeTrackPOD track{};
    track.start_db         = start_db;
    track.target_db        = target_db;
    track.current_db       = start_db;
    track.elapsed_sec      = 0.0f;
    track.duration_sec     = p_duration;
    track.player_id        = p_player_id;
    track.playback_mode    = static_cast<uint8_t>(mode);
    track.curve            = static_cast<uint8_t>(std::clamp<int32_t>(p_curve, 0, 3));
    track.stop_on_complete = p_stop_on_complete ? 1u : 0u;
    track.active           = 1u;

    for (core::AudioFadeTrackPOD &existing : local_fades_) {
        if (existing.playback_mode == track.playback_mode && existing.player_id == track.player_id) {
            existing = track;
            return;
        }
    }
    local_fades_.push_back(track);
}

int32_t AudioStreamManager::step_fades(float p_delta) {
    if (local_fades_.empty()) {
        return 0;
    }

    const uint32_t remaining = core::audio::step_audio_fades_batch(
        local_fades_.data(),
        local_fades_.size(),
        p_delta
    );

    for (const core::AudioFadeTrackPOD &tr : local_fades_) {
        const auto mode = static_cast<PlaybackType>(tr.playback_mode);
        _apply_player_volume_db(mode, tr.player_id, tr.current_db);
        if (tr.completed_this_step != 0u) {
            if (tr.stop_on_complete != 0u) {
                _stop_player_internal(mode, tr.player_id);
                if (mode == PLAYBACK_STREAM && tr.player_id == current_music_player_id_) {
                    current_music_player_id_     = -1;
                    current_music_zone_priority_ = -1000000;
                    current_music_playlist_id_   = godot::StringName();
                }
            }
            emit_signal("fade_completed", static_cast<int32_t>(mode), tr.player_id, tr.current_db);
        }
    }

    local_fades_.erase(
        std::remove_if(
            local_fades_.begin(),
            local_fades_.end(),
            [](const core::AudioFadeTrackPOD &p_tr) { return p_tr.active == 0u; }
        ),
        local_fades_.end()
    );

    return static_cast<int32_t>(remaining);
}

int32_t AudioStreamManager::play_playlist(
    int32_t p_playlist_id,
    int32_t p_stream_id,
    float p_from_playback_position
) {
    if (p_playlist_id < 0 || p_playlist_id >= audio_playlists_.size()) {
        return -1;
    }

    godot::Ref<godot::AudioStreamPlaylist> playlist = audio_playlists_[p_playlist_id];
    if (playlist.is_null()) {
        return -1;
    }

    godot::Ref<godot::AudioStream> stream_to_play;
    if (p_stream_id >= 0) {
        if (p_stream_id >= playlist->get_stream_count()) {
            return -1;
        }
        stream_to_play = playlist->get_list_stream(p_stream_id);
    } else {
        stream_to_play = playlist;
    }
    if (stream_to_play.is_null()) {
        return -1;
    }

    const int32_t ptype = (p_playlist_id < playback_types_.size())
        ? std::clamp<int32_t>(playback_types_[p_playlist_id], PLAYBACK_STREAM, PLAYBACK_STREAM_3D)
        : PLAYBACK_STREAM;

    const godot::StringName bus = (p_playlist_id < stream_busses_.size() && !stream_busses_[p_playlist_id].is_empty())
        ? godot::StringName(stream_busses_[p_playlist_id])
        : godot::StringName("Master");

    if (ptype == PLAYBACK_STREAM) {
        return play_stream(stream_to_play, bus, 0.0f, 1.0f, p_from_playback_position);
    }
    if (ptype == PLAYBACK_STREAM_2D) {
        return play_stream_at_2d(stream_to_play, godot::Vector2(), bus, 0.0f, 1.0f, p_from_playback_position);
    }
    return play_stream_at_3d(stream_to_play, godot::Vector3(), bus, 0.0f, 1.0f, p_from_playback_position);
}

int32_t AudioStreamManager::play_stream(
    const godot::Ref<godot::AudioStream> &p_stream,
    const godot::StringName &p_bus,
    float p_volume_db,
    float p_pitch_scale,
    float p_from_position
) {
    if (p_stream.is_null()) {
        return -1;
    }
    const int32_t idx = get_available_stream_player();
    if (idx < 0) {
        return -1;
    }
    if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer>(godot::ObjectDB::get_instance(stream_players_[idx]))) {
        p->set_bus(p_bus);
        p->set_stream(p_stream);
        p->set_volume_db(std::clamp(p_volume_db, -80.0f, 24.0f));
        p->set_pitch_scale(std::max(0.01f, p_pitch_scale));
        p->play(std::max(0.0f, p_from_position));
        emit_signal("player_started", static_cast<int32_t>(PLAYBACK_STREAM), idx);
        return idx;
    }
    return -1;
}

int32_t AudioStreamManager::play_stream_at_2d(
    const godot::Ref<godot::AudioStream> &p_stream,
    const godot::Vector2 &p_position,
    const godot::StringName &p_bus,
    float p_volume_db,
    float p_pitch_scale,
    float p_from_position
) {
    if (p_stream.is_null()) {
        return -1;
    }
    const int32_t idx = get_available_stream_player_2d();
    if (idx < 0) {
        return -1;
    }
    if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer2D>(godot::ObjectDB::get_instance(stream_players_2d_[idx]))) {
        p->set_bus(p_bus);
        p->set_stream(p_stream);
        p->set_volume_db(std::clamp(p_volume_db, -80.0f, 24.0f));
        p->set_pitch_scale(std::max(0.01f, p_pitch_scale));
        p->set_global_position(p_position);
        p->play(std::max(0.0f, p_from_position));
        emit_signal("player_started", static_cast<int32_t>(PLAYBACK_STREAM_2D), idx);
        return idx;
    }
    return -1;
}

int32_t AudioStreamManager::play_stream_at_3d(
    const godot::Ref<godot::AudioStream> &p_stream,
    const godot::Vector3 &p_position,
    const godot::StringName &p_bus,
    float p_volume_db,
    float p_pitch_scale,
    float p_from_position
) {
    if (p_stream.is_null()) {
        return -1;
    }
    const int32_t idx = get_available_stream_player_3d();
    if (idx < 0) {
        return -1;
    }
    if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer3D>(godot::ObjectDB::get_instance(stream_players_3d_[idx]))) {
        p->set_bus(p_bus);
        p->set_stream(p_stream);
        p->set_volume_db(std::clamp(p_volume_db, -80.0f, 24.0f));
        p->set_pitch_scale(std::max(0.01f, p_pitch_scale));
        p->set_global_position(p_position);
        p->play(std::max(0.0f, p_from_position));
        emit_signal("player_started", static_cast<int32_t>(PLAYBACK_STREAM_3D), idx);
        return idx;
    }
    return -1;
}

void AudioStreamManager::stop_player(int32_t p_player_type, int32_t p_player_id) {
    const auto mode = static_cast<PlaybackType>(std::clamp<int32_t>(p_player_type, PLAYBACK_STREAM, PLAYBACK_STREAM_3D));
    for (core::AudioFadeTrackPOD &tr : local_fades_) {
        if (tr.playback_mode == static_cast<uint8_t>(mode) && tr.player_id == p_player_id) {
            tr.active = 0u;
        }
    }
    _stop_player_internal(mode, p_player_id);
}

void AudioStreamManager::stop_all_players() {
    local_fades_.clear();
    for (size_t i = 0; i < stream_players_.size(); ++i) {
        _stop_player_internal(PLAYBACK_STREAM, static_cast<int32_t>(i));
    }
    for (size_t i = 0; i < stream_players_2d_.size(); ++i) {
        _stop_player_internal(PLAYBACK_STREAM_2D, static_cast<int32_t>(i));
    }
    for (size_t i = 0; i < stream_players_3d_.size(); ++i) {
        _stop_player_internal(PLAYBACK_STREAM_3D, static_cast<int32_t>(i));
    }
    active_complex_voices_.clear();
    current_music_player_id_     = -1;
    current_music_zone_priority_ = -1000000;
    current_music_playlist_id_   = godot::StringName();
}

godot::Node *AudioStreamManager::get_player(int32_t p_player_type, int32_t p_player_id) {
    int32_t idx = p_player_id;
    switch (p_player_type) {
        case PLAYBACK_STREAM:
            if (idx < 0) idx = get_available_stream_player();
            if (idx >= 0 && static_cast<size_t>(idx) < stream_players_.size()) {
                return godot::Object::cast_to<godot::Node>(godot::ObjectDB::get_instance(stream_players_[idx]));
            }
            return nullptr;
        case PLAYBACK_STREAM_2D:
            if (idx < 0) idx = get_available_stream_player_2d();
            if (idx >= 0 && static_cast<size_t>(idx) < stream_players_2d_.size()) {
                return godot::Object::cast_to<godot::Node>(godot::ObjectDB::get_instance(stream_players_2d_[idx]));
            }
            return nullptr;
        case PLAYBACK_STREAM_3D:
            if (idx < 0) idx = get_available_stream_player_3d();
            if (idx >= 0 && static_cast<size_t>(idx) < stream_players_3d_.size()) {
                return godot::Object::cast_to<godot::Node>(godot::ObjectDB::get_instance(stream_players_3d_[idx]));
            }
            return nullptr;
        default:
            return nullptr;
    }
}

int32_t AudioStreamManager::get_available_stream_player() {
    _prune_stale_players();
    return find_or_allocate_player<godot::AudioStreamPlayer>(
        this, _resolve_target_parent(PLAYBACK_STREAM), stream_players_, max_players_per_type_
    );
}

int32_t AudioStreamManager::get_available_stream_player_2d() {
    _prune_stale_players();
    return find_or_allocate_player<godot::AudioStreamPlayer2D>(
        this, _resolve_target_parent(PLAYBACK_STREAM_2D), stream_players_2d_, max_players_per_type_
    );
}

int32_t AudioStreamManager::get_available_stream_player_3d() {
    _prune_stale_players();
    return find_or_allocate_player<godot::AudioStreamPlayer3D>(
        this, _resolve_target_parent(PLAYBACK_STREAM_3D), stream_players_3d_, max_players_per_type_, true
    );
}

int32_t AudioStreamManager::_dispatch_layer_spec(
    const godot::Dictionary &p_spec,
    std::vector<ActiveVoiceRef> &r_out_voices
) {
    godot::Ref<godot::AudioStream> stream;
    if (p_spec.has("stream")) {
        stream = p_spec["stream"];
    } else if (p_spec.has("playlist_id")) {
        const int32_t pid = static_cast<int32_t>(p_spec["playlist_id"]);
        const int32_t sid = static_cast<int32_t>(p_spec.get("stream_id", -1));
        if (pid >= 0 && pid < audio_playlists_.size()) {
            godot::Ref<godot::AudioStreamPlaylist> pl = audio_playlists_[pid];
            if (pl.is_valid()) {
                stream = (sid >= 0 && sid < pl->get_stream_count())
                    ? pl->get_list_stream(sid)
                    : godot::Ref<godot::AudioStream>(pl);
            }
        }
    }
    if (stream.is_null()) {
        return 0;
    }

    const auto mode = static_cast<PlaybackType>(
        std::clamp<int32_t>(static_cast<int32_t>(p_spec.get("playback_type", PLAYBACK_STREAM)), PLAYBACK_STREAM, PLAYBACK_STREAM_3D)
    );
    const godot::StringName bus = p_spec.has("bus")
        ? godot::StringName(p_spec["bus"])
        : godot::StringName("Master");
    const float target_db = static_cast<float>(p_spec.get("volume_db", 0.0f));
    const float pitch     = static_cast<float>(p_spec.get("pitch_scale", 1.0f));
    const float from_pos  = static_cast<float>(p_spec.get("from_position", 0.0f));
    const float fade_in   = std::max(0.0f, static_cast<float>(p_spec.get("fade_in_sec", 0.0f)));
    const float init_db   = (fade_in > 1e-4f) ? -60.0f : target_db;

    int32_t pid = -1;
    if (mode == PLAYBACK_STREAM) {
        pid = play_stream(stream, bus, init_db, pitch, from_pos);
    } else if (mode == PLAYBACK_STREAM_2D) {
        const godot::Vector2 pos2 = p_spec.get("position_2d", godot::Vector2());
        pid = play_stream_at_2d(stream, pos2, bus, init_db, pitch, from_pos);
    } else {
        const godot::Vector3 pos3 = p_spec.get("position_3d", godot::Vector3());
        pid = play_stream_at_3d(stream, pos3, bus, init_db, pitch, from_pos);
    }

    if (pid < 0) {
        return 0;
    }
    if (fade_in > 1e-4f) {
        fade_player(mode, pid, target_db, fade_in, false);
    }
    r_out_voices.push_back(ActiveVoiceRef{mode, pid});
    return 1;
}

int32_t AudioStreamManager::start_complex_playback(const godot::String &p_playback_key) {
    if (!complex_playback_.has(p_playback_key)) {
        return 0;
    }

    stop_complex_playback(p_playback_key, 0.0f);

    std::vector<ActiveVoiceRef> started_voices;
    const godot::Variant entry = complex_playback_[p_playback_key];
    int32_t started = 0;

    if (entry.get_type() == godot::Variant::DICTIONARY) {
        started += _dispatch_layer_spec(entry, started_voices);
    } else if (entry.get_type() == godot::Variant::ARRAY) {
        const godot::Array layers = entry;
        for (int64_t i = 0; i < layers.size(); ++i) {
            if (layers[i].get_type() == godot::Variant::DICTIONARY) {
                started += _dispatch_layer_spec(layers[i], started_voices);
            }
        }
    }

    if (started > 0) {
        const std::string key_utf8 = p_playback_key.utf8().get_data();
        active_complex_voices_[key_utf8] = std::move(started_voices);
        emit_signal("complex_playback_started", p_playback_key, started);
    }
    return started;
}

void AudioStreamManager::stop_complex_playback(const godot::String &p_playback_key, float p_fade_out_sec) {
    const std::string key_utf8 = p_playback_key.utf8().get_data();
    auto it = active_complex_voices_.find(key_utf8);
    if (it == active_complex_voices_.end()) {
        return;
    }

    for (const ActiveVoiceRef &v : it->second) {
        if (p_fade_out_sec > 1e-4f) {
            fade_player(v.type, v.player_id, -60.0f, p_fade_out_sec, true);
        } else {
            stop_player(v.type, v.player_id);
        }
    }
    active_complex_voices_.erase(it);
    emit_signal("complex_playback_stopped", p_playback_key);
}

bool AudioStreamManager::is_complex_playback_active(const godot::String &p_playback_key) const {
    const std::string key_utf8 = p_playback_key.utf8().get_data();
    auto it = active_complex_voices_.find(key_utf8);
    if (it == active_complex_voices_.end()) {
        return false;
    }
    for (const ActiveVoiceRef &v : it->second) {
        if (v.type == PLAYBACK_STREAM && v.player_id >= 0 && static_cast<size_t>(v.player_id) < stream_players_.size()) {
            if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer>(godot::ObjectDB::get_instance(stream_players_[v.player_id]))) {
                if (p->is_playing()) return true;
            }
        } else if (v.type == PLAYBACK_STREAM_2D && v.player_id >= 0 && static_cast<size_t>(v.player_id) < stream_players_2d_.size()) {
            if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer2D>(godot::ObjectDB::get_instance(stream_players_2d_[v.player_id]))) {
                if (p->is_playing()) return true;
            }
        } else if (v.type == PLAYBACK_STREAM_3D && v.player_id >= 0 && static_cast<size_t>(v.player_id) < stream_players_3d_.size()) {
            if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer3D>(godot::ObjectDB::get_instance(stream_players_3d_[v.player_id]))) {
                if (p->is_playing()) return true;
            }
        }
    }
    return false;
}

int32_t AudioStreamManager::crossfade_music_track(
    const godot::StringName &p_playlist_id,
    const godot::Ref<godot::AudioStream> &p_track,
    float p_crossfade_sec,
    int32_t p_zone_priority
) {
    if (p_track.is_null()) {
        if (current_music_player_id_ >= 0 && p_playlist_id == current_music_playlist_id_) {
            const float fade_sec = std::max(0.0f, p_crossfade_sec);
            if (fade_sec > 1e-4f) {
                fade_player(PLAYBACK_STREAM, current_music_player_id_, -60.0f, fade_sec, true, static_cast<int32_t>(core::AudioFadeCurve::EQUAL_POWER));
            } else {
                stop_player(PLAYBACK_STREAM, current_music_player_id_);
            }
            current_music_player_id_     = -1;
            current_music_zone_priority_ = -1000000;
            current_music_playlist_id_   = godot::StringName();
        }
        return -1;
    }

    if (current_music_player_id_ >= 0 && p_zone_priority < current_music_zone_priority_) {
        if (auto *cur = godot::Object::cast_to<godot::AudioStreamPlayer>(get_player(PLAYBACK_STREAM, current_music_player_id_))) {
            if (cur->is_playing()) {
                return -1;
            }
        }
    }

    const float fade_sec = std::max(0.0f, p_crossfade_sec);
    if (current_music_player_id_ >= 0) {
        if (fade_sec > 1e-4f) {
            fade_player(
                PLAYBACK_STREAM,
                current_music_player_id_,
                -60.0f,
                fade_sec,
                true,
                static_cast<int32_t>(core::AudioFadeCurve::EQUAL_POWER)
            );
        } else {
            stop_player(PLAYBACK_STREAM, current_music_player_id_);
        }
    }

    const float start_db = (fade_sec > 1e-4f) ? -60.0f : 0.0f;
    const int32_t new_pid = play_stream(p_track, default_music_bus_, start_db, 1.0f, 0.0f);
    if (new_pid < 0) {
        return -1;
    }
    if (fade_sec > 1e-4f) {
        fade_player(
            PLAYBACK_STREAM,
            new_pid,
            0.0f,
            fade_sec,
            false,
            static_cast<int32_t>(core::AudioFadeCurve::EQUAL_POWER)
        );
    }

    current_music_player_id_     = new_pid;
    current_music_zone_priority_ = p_zone_priority;
    current_music_playlist_id_   = p_playlist_id;

    emit_signal("music_track_crossfaded", p_playlist_id, new_pid, p_zone_priority);
    return new_pid;
}

godot::Dictionary AudioStreamManager::get_active_player_counts() const {
    uint32_t playing_1d = 0u;
    uint32_t playing_2d = 0u;
    uint32_t playing_3d = 0u;

    for (const godot::ObjectID &id : stream_players_) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer>(godot::ObjectDB::get_instance(id))) {
            if (p->is_playing()) ++playing_1d;
        }
    }
    for (const godot::ObjectID &id : stream_players_2d_) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer2D>(godot::ObjectDB::get_instance(id))) {
            if (p->is_playing()) ++playing_2d;
        }
    }
    for (const godot::ObjectID &id : stream_players_3d_) {
        if (auto *p = godot::Object::cast_to<godot::AudioStreamPlayer3D>(godot::ObjectDB::get_instance(id))) {
            if (p->is_playing()) ++playing_3d;
        }
    }

    godot::Dictionary d;
    d["pooled_stream"]     = static_cast<uint32_t>(stream_players_.size());
    d["pooled_stream_2d"]  = static_cast<uint32_t>(stream_players_2d_.size());
    d["pooled_stream_3d"]  = static_cast<uint32_t>(stream_players_3d_.size());
    d["playing_stream"]    = playing_1d;
    d["playing_stream_2d"] = playing_2d;
    d["playing_stream_3d"] = playing_3d;
    d["active_fades"]      = static_cast<uint32_t>(local_fades_.size());
    d["active_complex"]    = static_cast<uint32_t>(active_complex_voices_.size());
    return d;
}

} // namespace ideam::godot_ext
