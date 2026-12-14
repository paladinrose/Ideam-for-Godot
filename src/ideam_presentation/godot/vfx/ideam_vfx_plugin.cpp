#ifdef TOOLS_ENABLED

#include "godot/vfx/ideam_vfx_plugin.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"
#include "godot/vfx/vfx_task_registration.h"

#include <godot_cpp/core/class_db.hpp>

#include <initializer_list>
#include <utility>

namespace ideam::godot_ext {

IdeamVfxPlugin *IdeamVfxPlugin::singleton = nullptr;

void IdeamVfxPlugin::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("get_plugin_domain_name"), &IdeamVfxPlugin::get_plugin_domain_name);
    ClassDB::bind_method(
        D_METHOD("is_tasks_handshake_available"),
        &IdeamVfxPlugin::is_tasks_handshake_available
    );
}

IdeamVfxPlugin::IdeamVfxPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamVfxPlugin::~IdeamVfxPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamVfxPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamVFX", true);
    register_to_ecosystem("WizardSettings", "IdeamVFX", godot::String(VFX_SETTINGS_PATH.data()));
    register_to_ecosystem("TaskManifests", "IdeamVFX", godot::String(VFX_TASK_MANIFEST_PATH));

    if (!vfx_inspector_.is_valid()) {
        vfx_inspector_.instantiate();
    }
    vfx_inspector_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(vfx_inspector_);

    _register_tools_and_services();
}

void IdeamVfxPlugin::_exit_tree() {
    _unregister_tools_and_services();

    if (vfx_inspector_.is_valid()) {
        remove_inspector_plugin(vfx_inspector_);
        vfx_inspector_.unref();
    }

    set_plugin_active("IdeamVFX", false);
    IdeamEditorPlugin::_exit_tree();
}

void IdeamVfxPlugin::_register_tools_and_services() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName plugin_id("IdeamVFX");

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
        d->set_help_topic_id(godot::StringName("IdeamVFX"));
        reg.register_tool_descriptor(d);
    };

    add_desc(
        "VfxParticleEmitter3D",
        TOOL_TIER_DOMAIN,
        "DOD Particle Emitter",
        "SoA particle emitter driving MultiMeshInstance3D, curve ramps, 3D field advection, and GPUParticles3D sub-emission.",
        {"VfxParticleEmitter3D", "VfxParticleProfileResource"},
        {"vfx", "particles", "multimesh", "advection"}
    );
    add_desc(
        "VfxFieldVolume3D",
        TOOL_TIER_DOMAIN,
        "3D Curl & Force Field Volume",
        "Divergence-free 3D curl noise, vortex swirl, radial attractor, and P2G density splat volume.",
        {"VfxFieldVolume3D"},
        {"vfx", "curl", "field", "density", "p2g"}
    );
    add_desc(
        "VfxTrailRibbon3D",
        TOOL_TIER_DOMAIN,
        "DOD Trail Ribbon Renderer",
        "Ring-history camera-billboarded or velocity-aligned triangle-list ribbon generator.",
        {"VfxTrailRibbon3D"},
        {"vfx", "ribbon", "trail", "billboard"}
    );
    add_desc(
        "DataOrientedVFX",
        TOOL_TIER_DOMAIN,
        "Data-Oriented VFX Coordinator",
        "Batch-steps particle pools, 3D fields, trail ribbons, and D1.5a2 particle streaming telemetry.",
        {"DataOrientedVFX", "GPUParticles3D", "CPUParticles3D"},
        {"vfx", "dod", "streaming", "telemetry"}
    );

    ToolServiceHook coord_hook;
    coord_hook.service_id  = godot::StringName(VFX_COORDINATOR_SERVICE);
    coord_hook.provider_id = plugin_id;
    coord_hook.priority    = 10;
    coord_hook.service_ptr = this;
    reg.register_service(std::move(coord_hook));
}

void IdeamVfxPlugin::_unregister_tools_and_services() {
    auto &reg = ToolRegistry::get_singleton();
    reg.unregister_all_for_plugin(godot::StringName("IdeamVFX"));
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
