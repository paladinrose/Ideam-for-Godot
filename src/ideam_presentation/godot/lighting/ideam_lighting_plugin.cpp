#ifdef TOOLS_ENABLED

#include "godot/lighting/ideam_lighting_plugin.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/lighting/lighting_task_registration.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/core/class_db.hpp>

#include <initializer_list>
#include <utility>

namespace ideam::godot_ext {

IdeamLightingPlugin *IdeamLightingPlugin::singleton = nullptr;

void IdeamLightingPlugin::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("get_plugin_domain_name"), &IdeamLightingPlugin::get_plugin_domain_name);
    ClassDB::bind_method(
        D_METHOD("is_tasks_handshake_available"),
        &IdeamLightingPlugin::is_tasks_handshake_available
    );
}

IdeamLightingPlugin::IdeamLightingPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamLightingPlugin::~IdeamLightingPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamLightingPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamLighting", true);
    register_to_ecosystem("WizardSettings", "IdeamLighting", godot::String(LIGHTING_SETTINGS_PATH.data()));
    register_to_ecosystem("TaskManifests", "IdeamLighting", godot::String(LIGHTING_TASK_MANIFEST_PATH));

    if (!lighting_inspector_.is_valid()) {
        lighting_inspector_.instantiate();
    }
    lighting_inspector_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(lighting_inspector_);

    _register_tools_and_services();
}

void IdeamLightingPlugin::_exit_tree() {
    _unregister_tools_and_services();

    if (lighting_inspector_.is_valid()) {
        remove_inspector_plugin(lighting_inspector_);
        lighting_inspector_.unref();
    }

    set_plugin_active("IdeamLighting", false);
    IdeamEditorPlugin::_exit_tree();
}

void IdeamLightingPlugin::_register_tools_and_services() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName plugin_id("IdeamLighting");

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
        d->set_help_topic_id(godot::StringName("IdeamLighting"));
        reg.register_tool_descriptor(d);
    };

    add_desc(
        "LightSource3D",
        TOOL_TIER_DOMAIN,
        "LightSource3D Fixture Controller",
        "Synchronized Light3D + emissive mesh fixture with Kelvin color temperature, DOD flicker modulation, and shadow toggling.",
        {"LightSource3D", "LightFlickerProfileResource", "Light3D"},
        {"lighting", "flicker", "kelvin", "emissive"}
    );
    add_desc(
        "LightmapSwapper",
        TOOL_TIER_DOMAIN,
        "Lightmap & State Swapper",
        "Named LightmapGIData + Environment state switcher with bitmask light gating, eased transitions, and RD texture blending.",
        {"LightmapSwapper", "LightmapGI", "LightmapGIData"},
        {"lighting", "lightmap", "gi", "transition"}
    );
    add_desc(
        "LightProbeGrid3D",
        TOOL_TIER_DOMAIN,
        "L2 SH Probe Volume",
        "Contiguous DOD L2 Spherical Harmonics irradiance grid with fast dynamic projection and batch GI sampling.",
        {"LightProbeGrid3D"},
        {"lighting", "gi", "spherical_harmonics", "probes"}
    );
    add_desc(
        "DataOrientedLighting",
        TOOL_TIER_DOMAIN,
        "Data-Oriented Lighting Coordinator",
        "Perceptual light importance and shadow-caster budget coordinator with std430 RenderingDevice SSBO sync.",
        {"DataOrientedLighting", "Light3D"},
        {"lighting", "dod", "budget", "ssbo"}
    );

    ToolServiceHook coord_hook;
    coord_hook.service_id  = godot::StringName(LIGHTING_COORDINATOR_SERVICE);
    coord_hook.provider_id = plugin_id;
    coord_hook.priority    = 10;
    coord_hook.service_ptr = this;
    reg.register_service(std::move(coord_hook));
}

void IdeamLightingPlugin::_unregister_tools_and_services() {
    auto &reg = ToolRegistry::get_singleton();
    reg.unregister_all_for_plugin(godot::StringName("IdeamLighting"));
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
