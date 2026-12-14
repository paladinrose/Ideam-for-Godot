#ifdef TOOLS_ENABLED

#include "godot/cinematography/ideam_cinematography_plugin.h"

#include "godot/cinematography/cinematography_task_registration.h"
#include "godot/geometry/geometry_resource.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/core/class_db.hpp>

#include <initializer_list>
#include <utility>

namespace ideam::godot_ext {

IdeamCinematographyPlugin *IdeamCinematographyPlugin::singleton = nullptr;

void IdeamCinematographyPlugin::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("get_plugin_domain_name"), &IdeamCinematographyPlugin::get_plugin_domain_name);
    ClassDB::bind_method(
        D_METHOD("is_tasks_handshake_available"),
        &IdeamCinematographyPlugin::is_tasks_handshake_available
    );
}

IdeamCinematographyPlugin::IdeamCinematographyPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamCinematographyPlugin::~IdeamCinematographyPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamCinematographyPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamCinematography", true);
    register_to_ecosystem("WizardSettings", "IdeamCinematography", godot::String(CINEMATOGRAPHY_SETTINGS_PATH.data()));
    register_to_ecosystem("TaskManifests", "IdeamCinematography", godot::String(CINEMATOGRAPHY_TASK_MANIFEST_PATH));

    if (!cinematography_inspector_.is_valid()) {
        cinematography_inspector_.instantiate();
    }
    cinematography_inspector_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(cinematography_inspector_);

    _register_tools_and_services();
}

void IdeamCinematographyPlugin::_exit_tree() {
    _unregister_tools_and_services();

    if (cinematography_inspector_.is_valid()) {
        remove_inspector_plugin(cinematography_inspector_);
        cinematography_inspector_.unref();
    }

    set_plugin_active("IdeamCinematography", false);
    IdeamEditorPlugin::_exit_tree();
}

void IdeamCinematographyPlugin::_register_tools_and_services() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName plugin_id("IdeamCinematography");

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
        d->set_help_topic_id(godot::StringName("IdeamCinematography"));
        reg.register_tool_descriptor(d);
    };

    add_desc(
        "ShadowNode3D",
        TOOL_TIER_DOMAIN,
        "Shadow Transform Controller",
        "Samples a source Node3D or XR eye pose and applies multiplicative scalars and additive offsets onto a target Node3D.",
        {"ShadowNode3D"},
        {"cinematography", "shadow", "transform", "portal", "skybox", "xr"}
    );
    add_desc(
        "LayeredCameraRig3D",
        TOOL_TIER_DOMAIN,
        "Layered Multi-Camera & XR Stereo Rig",
        "Synchronizes secondary Camera3D/SubViewport pairs for portals, 3D skyboxes, and overlays with automatic OpenXR dual-eye stereo and oblique clipping.",
        {"LayeredCameraRig3D", "CameraLensProfileResource"},
        {"cinematography", "portal", "skybox", "xr", "stereo", "subviewport"}
    );
    add_desc(
        "CameraRig3D",
        TOOL_TIER_DOMAIN,
        "Virtual Camera Shot Rig",
        "Priority-blended virtual camera rig supporting follow/look-at, IdeamSplines rails with Bishop frames, orbits, shake, and XR comfort modes.",
        {"CameraRig3D"},
        {"cinematography", "camera", "rail", "spline", "xr"}
    );
    add_desc(
        "DataOrientedCinematography",
        TOOL_TIER_DOMAIN,
        "Data-Oriented Cinematography Coordinator",
        "Batch-evaluates ShadowNode3Ds, LayeredCameraRig3Ds, and CameraRig3Ds with active XR detection and frustum extraction.",
        {"DataOrientedCinematography", "Camera3D", "XRCamera3D"},
        {"cinematography", "dod", "frustum", "xr"}
    );

    ToolServiceHook coord_hook;
    coord_hook.service_id  = godot::StringName(CINEMATOGRAPHY_COORDINATOR_SERVICE);
    coord_hook.provider_id = plugin_id;
    coord_hook.priority    = 10;
    coord_hook.service_ptr = this;
    reg.register_service(std::move(coord_hook));
}

void IdeamCinematographyPlugin::_unregister_tools_and_services() {
    auto &reg = ToolRegistry::get_singleton();
    reg.unregister_all_for_plugin(godot::StringName("IdeamCinematography"));
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
