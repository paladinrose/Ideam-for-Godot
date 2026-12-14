#include "godot/audio/audio_registration.h"

#include "godot/audio/audio_occluder_mesh_3d.h"
#include "godot/audio/audio_stream_manager.h"
#include "godot/audio/audio_task_registration.h"
#include "godot/audio/data_oriented_audio.h"
#include "godot/audio/spatial_audio_emitter_3d.h"
#include "godot/tools/tool_registry.h"

#ifdef TOOLS_ENABLED
#include "godot/audio/editor/audio_inspector.h"
#include "godot/audio/ideam_audio_plugin.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

#include <utility>

namespace ideam::godot_ext {

namespace {
constexpr const char *RUNTIME_AUDIO_PROVIDER          = "IdeamAudioRuntime";
constexpr const char *AUDIO_CYMATICS_SERVICE_ID       = "ideam.audio.cymatics_bridge";
constexpr const char *AUDIO_MESH_OCCLUSION_SERVICE_ID = "ideam.audio.mesh_occlusion";
constexpr const char *AUDIO_QUERY_SERVICE_ID          = "ideam.audio.query";
} // namespace

void register_audio_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(AudioStreamManager);
        GDREGISTER_CLASS(SpatialAudioEmitter3D);
        GDREGISTER_CLASS(AudioOccluderMesh3D);
        GDREGISTER_CLASS(DataOrientedAudio);
        register_audio_task_domain();

        auto &reg = ToolRegistry::get_singleton();

        // 1. Neutral IdeamCymatics bridge hook ("ideam.audio.cymatics_bridge", invoke-only)
        ToolServiceHook cymatics_hook;
        cymatics_hook.service_id  = godot::StringName(AUDIO_CYMATICS_SERVICE_ID);
        cymatics_hook.provider_id = godot::StringName(RUNTIME_AUDIO_PROVIDER);
        cymatics_hook.priority    = 50;
        cymatics_hook.service_ptr = nullptr;
        cymatics_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            DataOrientedAudio *coord = DataOrientedAudio::get_active_coordinator();
            if (p_action == godot::StringName("get_fft_peaks")) {
                const godot::StringName bus_name = p_args.has("bus_name")
                    ? godot::StringName(p_args["bus_name"])
                    : godot::StringName("Master");
                const int32_t band_count = static_cast<int32_t>(p_args.get("band_count", 4));
                if (coord) {
                    return coord->query_fft_peaks(bus_name, band_count);
                }
                return DataOrientedAudio::sample_audio_server_fft_peaks(bus_name, band_count);
            }
            if (p_action == godot::StringName("playlist_activated")) {
                if (!coord) {
                    return false;
                }
                const godot::StringName playlist_id = p_args.has("playlist_id")
                    ? godot::StringName(p_args["playlist_id"])
                    : godot::StringName();
                godot::Ref<godot::AudioStream> track;
                if (p_args.has("track")) {
                    const godot::Variant v = p_args["track"];
                    if (v.get_type() == godot::Variant::OBJECT) {
                        track = v;
                    }
                }
                const float crossfade_sec   = static_cast<float>(p_args.get("crossfade_seconds", 1.5f));
                const int32_t zone_priority = static_cast<int32_t>(p_args.get("zone_priority", 0));
                return coord->handle_cymatics_playlist_activated(playlist_id, track, crossfade_sec, zone_priority);
            }
            return godot::Variant();
        };
        reg.register_service(std::move(cymatics_hook));

        // 2. Neutral IdeamMesh acoustic occlusion hook ("ideam.audio.mesh_occlusion", priority 40 so external accelerators can override)
        ToolServiceHook occlusion_hook;
        occlusion_hook.service_id  = godot::StringName(AUDIO_MESH_OCCLUSION_SERVICE_ID);
        occlusion_hook.provider_id = godot::StringName(RUNTIME_AUDIO_PROVIDER);
        occlusion_hook.priority    = 40;
        occlusion_hook.service_ptr = nullptr;
        occlusion_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            DataOrientedAudio *coord = DataOrientedAudio::get_active_coordinator();
            if (!coord) {
                return godot::Variant();
            }
            if (p_action == godot::StringName("evaluate_segment")) {
                const godot::Vector3 listener = p_args.get("listener", godot::Vector3());
                const godot::Vector3 emitter  = p_args.get("emitter", godot::Vector3());
                const float tx_per_hit        = static_cast<float>(p_args.get("transmission_per_hit", -1.0f));
                const int32_t max_hits        = static_cast<int32_t>(p_args.get("max_hits", -1));
                return coord->evaluate_mesh_occlusion_segment(listener, emitter, tx_per_hit, max_hits);
            }
            if (p_action == godot::StringName("evaluate_batch")) {
                const godot::Vector3 listener = p_args.get("listener", godot::Vector3());
                const godot::PackedVector3Array emitters = p_args.get("emitters", godot::PackedVector3Array());
                return coord->evaluate_mesh_occlusion_batch(listener, emitters);
            }
            if (p_action == godot::StringName("get_occluder_count")) {
                return coord->get_dod().get_occluder_count();
            }
            return godot::Variant();
        };
        reg.register_service(std::move(occlusion_hook));

        // 3. Runtime IdeamAudio query service ("ideam.audio.query", invoke-only)
        ToolServiceHook query_hook;
        query_hook.service_id  = godot::StringName(AUDIO_QUERY_SERVICE_ID);
        query_hook.provider_id = godot::StringName(RUNTIME_AUDIO_PROVIDER);
        query_hook.priority    = 50;
        query_hook.service_ptr = nullptr;
        query_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            if (p_action == godot::StringName("is_cymatics_bridge_active")) {
                return ToolRegistry::get_singleton().find_service(godot::StringName(AUDIO_CYMATICS_SERVICE_ID)) != nullptr;
            }
            DataOrientedAudio *coord = DataOrientedAudio::get_active_coordinator();
            if (p_action == godot::StringName("get_fft_peaks")) {
                const godot::StringName bus_name = p_args.has("bus_name")
                    ? godot::StringName(p_args["bus_name"])
                    : godot::StringName("Master");
                const int32_t band_count = static_cast<int32_t>(p_args.get("band_count", 4));
                return coord
                    ? coord->query_fft_peaks(bus_name, band_count)
                    : DataOrientedAudio::sample_audio_server_fft_peaks(bus_name, band_count);
            }
            if (!coord) {
                return godot::Variant();
            }
            if (p_action == godot::StringName("get_spectrum_bands")) {
                return coord->get_spectrum_bands();
            }
            if (p_action == godot::StringName("get_onset_flags")) {
                return coord->get_onset_flags();
            }
            if (p_action == godot::StringName("get_telemetry")) {
                return coord->get_telemetry();
            }
            return godot::Variant();
        };
        reg.register_service(std::move(query_hook));
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(AudioInspector);
        GDREGISTER_CLASS(IdeamAudioPlugin);
        godot::EditorPlugins::add_by_type<IdeamAudioPlugin>();
    }
#endif
}

void unregister_audio_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ToolRegistry::get_singleton().unregister_provider_services(godot::StringName(RUNTIME_AUDIO_PROVIDER));
        unregister_audio_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        godot::EditorPlugins::remove_by_type<IdeamAudioPlugin>();
    }
#endif
}

} // namespace ideam::godot_ext
