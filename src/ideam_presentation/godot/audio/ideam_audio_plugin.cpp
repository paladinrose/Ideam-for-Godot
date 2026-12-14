#ifdef TOOLS_ENABLED

#include "godot/audio/ideam_audio_plugin.h"

#include "godot/audio/audio_task_registration.h"
#include "godot/geometry/geometry_resource.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/core/class_db.hpp>

#include <initializer_list>
#include <utility>

namespace ideam::godot_ext {

IdeamAudioPlugin *IdeamAudioPlugin::singleton = nullptr;

void IdeamAudioPlugin::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("get_plugin_domain_name"), &IdeamAudioPlugin::get_plugin_domain_name);
    ClassDB::bind_method(D_METHOD("is_tasks_handshake_available"), &IdeamAudioPlugin::is_tasks_handshake_available);
    ClassDB::bind_method(D_METHOD("is_cymatics_handshake_available"), &IdeamAudioPlugin::is_cymatics_handshake_available);
    ClassDB::bind_method(D_METHOD("is_mesh_occlusion_hook_available"), &IdeamAudioPlugin::is_mesh_occlusion_hook_available);
}

IdeamAudioPlugin::IdeamAudioPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamAudioPlugin::~IdeamAudioPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamAudioPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamAudio", true);
    register_to_ecosystem("WizardSettings", "IdeamAudio", godot::String(AUDIO_SETTINGS_PATH.data()));
    register_to_ecosystem("TaskManifests", "IdeamAudio", godot::String(AUDIO_TASK_MANIFEST_PATH));

    if (!audio_inspector_.is_valid()) {
        audio_inspector_.instantiate();
    }
    audio_inspector_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(audio_inspector_);

    _register_tools_and_services();
}

void IdeamAudioPlugin::_exit_tree() {
    _unregister_tools_and_services();

    if (audio_inspector_.is_valid()) {
        remove_inspector_plugin(audio_inspector_);
        audio_inspector_.unref();
    }

    set_plugin_active("IdeamAudio", false);
    IdeamEditorPlugin::_exit_tree();
}

void IdeamAudioPlugin::_register_tools_and_services() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName plugin_id("IdeamAudio");

    if (godot::EditorUndoRedoManager *ed_ur = get_undo_redo()) {
        ToolServiceHook ur_hook;
        ur_hook.service_id  = godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID);
        ur_hook.provider_id = plugin_id;
        ur_hook.priority    = 25;
        ur_hook.service_ptr = ed_ur;
        reg.register_service(std::move(ur_hook));
    }

    auto add_desc = [&](const char *p_id, ToolTier p_tier, const char *p_name, const char *p_desc,
                        std::initializer_list<const char *> p_classes, std::initializer_list<const char *> p_tags) {
        godot::Ref<ToolDescriptor> d;
        d.instantiate();
        d->set_tool_id(godot::StringName(p_id));
        d->set_tier(p_tier);
        d->set_plugin_id(plugin_id);
        d->set_display_name(p_name);
        d->set_description(p_desc);
        godot::PackedStringArray cls;
        for (const char *c : p_classes) cls.append(c);
        d->set_handled_classes(cls);
        godot::PackedStringArray tgs;
        for (const char *t : p_tags) tgs.append(t);
        d->set_semantic_tags(tgs);
        d->set_help_topic_id(godot::StringName("IdeamAudio"));
        reg.register_tool_descriptor(d);
    };

    add_desc(
        "AudioStreamManager",
        TOOL_TIER_DOMAIN,
        "DOD Audio Stream Manager",
        "Pooled 1D/2D/3D AudioStreamPlayer orchestrator with playlists, complex multi-layer playback, DOD fades, and music crossfading.",
        {"AudioStreamManager"},
        {"audio", "playlist", "pool", "fade", "crossfade"}
    );
    add_desc(
        "SpatialAudioEmitter3D",
        TOOL_TIER_DOMAIN,
        "Spatial 3D Audio Emitter",
        "Batch-evaluated 3D emitter with Doppler pitch shift, distance attenuation, air absorption, and mesh occlusion.",
        {"SpatialAudioEmitter3D"},
        {"audio", "spatial", "doppler", "occlusion"}
    );
    add_desc(
        "AudioOccluderMesh3D",
        TOOL_TIER_DOMAIN,
        "Acoustic Occluder Mesh",
        "Extracts world-space triangles from Godot Mesh / MeshInstance3D or IdeamMesh ISurfaceQuadMeshProvider for acoustic raycasts.",
        {"AudioOccluderMesh3D"},
        {"audio", "occlusion", "mesh", "raycast"}
    );
    add_desc(
        "DataOrientedAudio",
        TOOL_TIER_DOMAIN,
        "Data-Oriented Audio Coordinator",
        "Coordinates pooled playback fades, spatial emitters, acoustic occlusion, FFT spectrum/onset capture, and IdeamCymatics hooks.",
        {"DataOrientedAudio", "AudioStreamPlayer", "AudioStreamPlayer2D", "AudioStreamPlayer3D"},
        {"audio", "dod", "spectrum", "cymatics", "telemetry"}
    );

    ToolServiceHook coord_hook;
    coord_hook.service_id  = godot::StringName(AUDIO_COORDINATOR_SERVICE);
    coord_hook.provider_id = plugin_id;
    coord_hook.priority    = 10;
    coord_hook.service_ptr = this;
    reg.register_service(std::move(coord_hook));
}

void IdeamAudioPlugin::_unregister_tools_and_services() {
    auto &reg = ToolRegistry::get_singleton();
    reg.unregister_all_for_plugin(godot::StringName("IdeamAudio"));
}

bool IdeamAudioPlugin::is_cymatics_handshake_available() const {
    return is_plugin_active("IdeamCymatics") ||
           ToolRegistry::get_singleton().find_service(godot::StringName("ideam.audio.cymatics_bridge")) != nullptr;
}

bool IdeamAudioPlugin::is_mesh_occlusion_hook_available() const {
    return ToolRegistry::get_singleton().find_service(godot::StringName("ideam.audio.mesh_occlusion")) != nullptr;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
