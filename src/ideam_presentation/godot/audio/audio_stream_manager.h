#pragma once

/**
 * @file audio_stream_manager.h
 * @brief C++26 DOD pooled audio playback and sequencing node (`AudioStreamManager`),
 *        modernized from legacy `AudioStream_Manager` (`audioStream_manager.gd`).
 *
 * Manages pooled `AudioStreamPlayer`, `AudioStreamPlayer2D`, and `AudioStreamPlayer3D`
 * nodes, playlist dispatch, multi-layer `complex_playback` dictionaries, DOD-stepped
 * decibel fades, and priority-aware music crossfades for `IdeamCymatics`.
 *
 * @note Thread-safety: Scene-tree node pooling and `AudioStreamPlayer*` calls must run
 *       on the Godot main thread.
 */

#include "export.h"
#include "core/audio/audio_common.h"

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/audio_stream_player2d.hpp>
#include <godot_cpp/classes/audio_stream_player3d.hpp>
#include <godot_cpp/classes/audio_stream_playlist.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Pooled 1D/2D/3D `AudioStreamPlayer` orchestrator with DOD fades and layered playback.
 */
class IDEAM_PRESENTATION_API AudioStreamManager : public godot::Node {
    GDCLASS(AudioStreamManager, godot::Node)

public:
    enum PlaybackType {
        PLAYBACK_STREAM    = 0,
        PLAYBACK_STREAM_2D = 1,
        PLAYBACK_STREAM_3D = 2
    };

    struct ActiveVoiceRef {
        PlaybackType type = PLAYBACK_STREAM;
        int32_t player_id = -1;
    };

private:
    godot::TypedArray<godot::AudioStreamPlaylist> audio_playlists_;
    godot::PackedInt32Array playback_types_;
    godot::PackedStringArray stream_busses_;
    int32_t max_players_per_type_ = 0;

    godot::NodePath audio_stream_player_target_;
    godot::NodePath audio_stream_player_2d_target_;
    godot::NodePath audio_stream_player_3d_target_;
    godot::Dictionary complex_playback_;
    bool auto_process_fades_ = true;
    godot::StringName default_music_bus_ = godot::StringName("Master");

    std::vector<godot::ObjectID> stream_players_;
    std::vector<godot::ObjectID> stream_players_2d_;
    std::vector<godot::ObjectID> stream_players_3d_;

    std::vector<core::AudioFadeTrackPOD> local_fades_;
    std::unordered_map<std::string, std::vector<ActiveVoiceRef>> active_complex_voices_;

    int32_t current_music_player_id_     = -1;
    int32_t current_music_zone_priority_ = -1000000;
    godot::StringName current_music_playlist_id_;

    [[nodiscard]] godot::Node *_resolve_target_parent(PlaybackType p_type) const;
    void _apply_player_volume_db(PlaybackType p_type, int32_t p_player_id, float p_db);
    void _stop_player_internal(PlaybackType p_type, int32_t p_player_id);
    [[nodiscard]] float _get_player_volume_db(PlaybackType p_type, int32_t p_player_id) const;
    void _prune_stale_players();
    [[nodiscard]] int32_t _dispatch_layer_spec(const godot::Dictionary &p_spec, std::vector<ActiveVoiceRef> &r_out_voices);

protected:
    static void _bind_methods();

public:
    AudioStreamManager() = default;
    ~AudioStreamManager() override = default;

    void _enter_tree() override;
    void _exit_tree() override;
    void _process(double p_delta) override;

    void set_audio_playlists(const godot::TypedArray<godot::AudioStreamPlaylist> &p_playlists);
    [[nodiscard]] godot::TypedArray<godot::AudioStreamPlaylist> get_audio_playlists() const { return audio_playlists_; }

    void set_playback_types(const godot::PackedInt32Array &p_types);
    [[nodiscard]] godot::PackedInt32Array get_playback_types() const { return playback_types_; }

    void set_stream_busses(const godot::PackedStringArray &p_busses);
    [[nodiscard]] godot::PackedStringArray get_stream_busses() const { return stream_busses_; }

    void set_max_players_per_type(int32_t p_max);
    [[nodiscard]] int32_t get_max_players_per_type() const noexcept { return max_players_per_type_; }

    void set_audio_stream_player_target(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_audio_stream_player_target() const { return audio_stream_player_target_; }

    void set_audio_stream_player_2d_target(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_audio_stream_player_2d_target() const { return audio_stream_player_2d_target_; }

    void set_audio_stream_player_3d_target(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_audio_stream_player_3d_target() const { return audio_stream_player_3d_target_; }

    void set_complex_playback(const godot::Dictionary &p_complex);
    [[nodiscard]] godot::Dictionary get_complex_playback() const { return complex_playback_; }

    void set_auto_process_fades(bool p_auto);
    [[nodiscard]] bool get_auto_process_fades() const noexcept { return auto_process_fades_; }

    void set_default_music_bus(const godot::StringName &p_bus);
    [[nodiscard]] godot::StringName get_default_music_bus() const { return default_music_bus_; }

    /** @brief Enqueues a DOD fade on pooled player `(p_player_type, p_player_id)` over `p_duration` seconds. */
    void fade_player(
        int32_t p_player_type,
        int32_t p_player_id,
        float p_fade_to_db,
        float p_duration,
        bool p_stop_on_complete = false,
        int32_t p_curve = static_cast<int32_t>(core::AudioFadeCurve::LOGARITHMIC_DB)
    );

    /** @brief Steps all active local DOD fade tracks over `p_delta` seconds; returns remaining active fade count. */
    int32_t step_fades(float p_delta);

    /** @brief Plays playlist `p_playlist_id` (optionally specific `p_stream_id >= 0`), returning allocated player index or `-1`. */
    int32_t play_playlist(int32_t p_playlist_id, int32_t p_stream_id = -1, float p_from_playback_position = 0.0f);

    /** @brief Plays a non-positional `AudioStream` on a pooled `AudioStreamPlayer`, returning its pool index. */
    int32_t play_stream(
        const godot::Ref<godot::AudioStream> &p_stream,
        const godot::StringName &p_bus = godot::StringName("Master"),
        float p_volume_db = 0.0f,
        float p_pitch_scale = 1.0f,
        float p_from_position = 0.0f
    );

    /** @brief Plays an `AudioStream` at a 2D position on a pooled `AudioStreamPlayer2D`. */
    int32_t play_stream_at_2d(
        const godot::Ref<godot::AudioStream> &p_stream,
        const godot::Vector2 &p_position,
        const godot::StringName &p_bus = godot::StringName("Master"),
        float p_volume_db = 0.0f,
        float p_pitch_scale = 1.0f,
        float p_from_position = 0.0f
    );

    /** @brief Plays an `AudioStream` at a 3D position on a pooled `AudioStreamPlayer3D`. */
    int32_t play_stream_at_3d(
        const godot::Ref<godot::AudioStream> &p_stream,
        const godot::Vector3 &p_position,
        const godot::StringName &p_bus = godot::StringName("Master"),
        float p_volume_db = 0.0f,
        float p_pitch_scale = 1.0f,
        float p_from_position = 0.0f
    );

    /** @brief Stops a pooled player by `(p_player_type, p_player_id)`. */
    void stop_player(int32_t p_player_type, int32_t p_player_id);

    /** @brief Stops all active pooled players and cancels active fades. */
    void stop_all_players();

    /** @brief Returns the pooled `Node*` (`AudioStreamPlayer*`) or allocates one when `p_player_id < 0`. */
    [[nodiscard]] godot::Node *get_player(int32_t p_player_type, int32_t p_player_id);

    [[nodiscard]] int32_t get_available_stream_player();
    [[nodiscard]] int32_t get_available_stream_player_2d();
    [[nodiscard]] int32_t get_available_stream_player_3d();

    /** @brief Starts a configured entry in `complex_playback` by key; returns count of voices started. */
    int32_t start_complex_playback(const godot::String &p_playback_key);
    /** @brief Stops (or fades out over `p_fade_out_sec`) voices associated with `p_playback_key`. */
    void stop_complex_playback(const godot::String &p_playback_key, float p_fade_out_sec = 0.0f);
    [[nodiscard]] bool is_complex_playback_active(const godot::String &p_playback_key) const;

    /**
     * @brief Crossfades into a new music stream (used by `IdeamCymatics` `MusicZoneNode3D` transitions).
     * @return Allocated `AudioStreamPlayer` index, or `-1` if skipped by zone priority or invalid stream.
     */
    int32_t crossfade_music_track(
        const godot::StringName &p_playlist_id,
        const godot::Ref<godot::AudioStream> &p_track,
        float p_crossfade_sec = 1.5f,
        int32_t p_zone_priority = 0
    );

    /** @brief Returns pooled/active counts per player type and active fades/complex keys. */
    [[nodiscard]] godot::Dictionary get_active_player_counts() const;
    [[nodiscard]] uint32_t get_active_fade_count() const noexcept { return static_cast<uint32_t>(local_fades_.size()); }
    [[nodiscard]] uint32_t get_active_complex_count() const noexcept { return static_cast<uint32_t>(active_complex_voices_.size()); }
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::AudioStreamManager::PlaybackType);
