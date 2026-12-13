#ifdef TOOLS_ENABLED

#include "godot/cymatics/ideam_cymatics_plugin.h"

#include "core/tasks/registration/ideam_task_registry.h"
#include "godot/cymatics/cymatics_audio_bridge.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"
#include "godot/worldgen_undo_helper.h"

#include <utility>

namespace ideam::godot_ext {

void IdeamCymaticsPlugin::_bind_methods() {
    godot::ClassDB::bind_method(
        godot::D_METHOD("get_plugin_domain_name"),
        &IdeamCymaticsPlugin::get_plugin_domain_name
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_audio_handshake_available"),
        &IdeamCymaticsPlugin::is_audio_handshake_available
    );
}

void IdeamCymaticsPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamCymatics", true);
    register_to_ecosystem("WizardSettings", "IdeamCymatics", godot::String(CYMATICS_SETTINGS_PATH.data()));

    if (godot::EditorUndoRedoManager *ed_ur = get_undo_redo()) {
        ToolServiceHook ur_hook;
        ur_hook.service_id  = godot::StringName(worldgen::detail::WORLDGEN_EDITOR_UNDO_REDO_SERVICE_ID);
        ur_hook.provider_id = godot::StringName("IdeamCymatics");
        ur_hook.priority    = 10;
        ur_hook.service_ptr = ed_ur;
        ToolRegistry::get_singleton().register_service(std::move(ur_hook));
    }

    if (core::IdeamTaskRegistry *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        task_reg->set_domain_active(godot::StringName("IdeamCymatics"), true);
    }

    inspector_plugin_.instantiate();
    inspector_plugin_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(inspector_plugin_);

    music_zone_gizmo_.instantiate();
    music_zone_gizmo_->set_tool_context(get_or_create_plugin_tool_context());
    register_ideam_gizmo(music_zone_gizmo_);

    godot::Ref<ToolDescriptor> desc;
    desc.instantiate();
    desc->set_tool_id(godot::StringName("IdeamCymatics"));
    desc->set_tier(TOOL_TIER_DOMAIN);
    desc->set_plugin_id(godot::StringName("IdeamCymatics"));
    desc->set_display_name("Cymatic Map & Acoustic Zones");
    desc->set_description("2D/3D FDTD acoustic waves, Chladni/Bessel modal fields, and spatial Jukebox music zones.");
    godot::PackedStringArray classes;
    classes.push_back("CymaticMap");
    classes.push_back("JukeboxResource");
    classes.push_back("MusicZoneNode3D");
    desc->set_handled_classes(classes);
    godot::PackedStringArray tags;
    tags.push_back("acoustics");
    tags.push_back("cymatics");
    tags.push_back("audio");
    tags.push_back("music_zone");
    desc->set_semantic_tags(tags);
    desc->set_help_topic_id(godot::StringName("IdeamCymatics"));
    ToolRegistry::get_singleton().register_tool_descriptor(desc);
}

void IdeamCymaticsPlugin::_exit_tree() {
    auto &reg = ToolRegistry::get_singleton();
    reg.unregister_plugin_tools(godot::StringName("IdeamCymatics"));
    reg.unregister_provider_services(godot::StringName("IdeamCymatics"));
    cleanup_ideam_spatial_registrations();
    music_zone_gizmo_.unref();
    if (inspector_plugin_.is_valid()) {
        remove_inspector_plugin(inspector_plugin_);
        inspector_plugin_.unref();
    }
    if (core::IdeamTaskRegistry *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        task_reg->set_domain_active(godot::StringName("IdeamCymatics"), false);
    }
    set_plugin_active("IdeamCymatics", false);
    IdeamEditorPlugin::_exit_tree();
}

bool IdeamCymaticsPlugin::is_audio_handshake_available() const {
    return is_plugin_active("IdeamAudio") || cymatics::detail::is_audio_cymatics_service_available();
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
