#pragma once

/**
 * @file cymatics_audio_bridge.h
 * @brief Cycle-free neutral `ToolRegistry` bridge for optional `IdeamAudio` integration.
 */

#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <cstdint>

namespace ideam::godot_ext::cymatics::detail {

/// Neutral `ToolRegistry` service ID optionally registered by `ideam_presentation` (`IdeamAudio`).
inline constexpr const char *IDEAM_AUDIO_CYMATICS_SERVICE_ID = "ideam.audio.cymatics_bridge";

/**
 * @brief Returns `true` when an optional `IdeamAudio` bridge service is registered in `ToolRegistry`.
 */
[[nodiscard]] inline bool is_audio_cymatics_service_available() {
    return ToolRegistry::get_singleton().find_service(
        godot::StringName(IDEAM_AUDIO_CYMATICS_SERVICE_ID)
    ) != nullptr;
}

/**
 * @brief Queries live FFT peak gains from the optional `IdeamAudio` service hook.
 * @return Empty array if `IdeamAudio` is not loaded or returns no peak data.
 */
[[nodiscard]] inline godot::PackedFloat32Array query_audio_fft_peaks(
    const godot::StringName &p_bus_name = godot::StringName("Master"),
    int p_band_count                    = 4
) {
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_AUDIO_CYMATICS_SERVICE_ID))) {
        if (hook->invoke) {
            godot::Dictionary args;
            args["bus_name"]   = p_bus_name;
            args["band_count"] = p_band_count;
            const godot::Variant res = hook->invoke(godot::StringName("get_fft_peaks"), args);
            if (res.get_type() == godot::Variant::PACKED_FLOAT32_ARRAY) {
                return res;
            }
        }
    }
    return godot::PackedFloat32Array();
}

/**
 * @brief Dispatches active `MusicZoneNode3D` playlist transitions to `IdeamAudio` when available.
 */
inline void notify_audio_playlist_activated(
    const godot::StringName &p_playlist_id,
    const godot::Ref<godot::AudioStream> &p_track,
    float p_crossfade_sec,
    int32_t p_zone_priority
) {
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_AUDIO_CYMATICS_SERVICE_ID))) {
        if (hook->invoke) {
            godot::Dictionary args;
            args["playlist_id"]       = p_playlist_id;
            args["track"]             = p_track;
            args["crossfade_seconds"] = p_crossfade_sec;
            args["zone_priority"]     = p_zone_priority;
            (void)hook->invoke(godot::StringName("playlist_activated"), args);
        }
    }
}

} // namespace ideam::godot_ext::cymatics::detail
