#ifdef TOOLS_ENABLED

#include "godot/surfaces/ideam_surfaces_plugin.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/surfaces/ui/surface_patch_control.h"
#include "godot/surfaces/ui/surfaces_composer.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <initializer_list>
#include <utility>

namespace ideam::godot_ext {

IdeamSurfacesPlugin *IdeamSurfacesPlugin::singleton = nullptr;

void IdeamSurfacesPlugin::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("open_surfaces_composer"), &IdeamSurfacesPlugin::open_surfaces_composer);
    ClassDB::bind_method(D_METHOD("_on_surface_mode_changed", "mode_id"), &IdeamSurfacesPlugin::_on_surface_mode_changed);

    ClassDB::bind_method(D_METHOD("get_plugin_domain_name"), &IdeamSurfacesPlugin::get_plugin_domain_name);
    ClassDB::bind_method(D_METHOD("is_splines_handshake_available"), &IdeamSurfacesPlugin::is_splines_handshake_available);
    ClassDB::bind_method(D_METHOD("is_geometry_handshake_available"), &IdeamSurfacesPlugin::is_geometry_handshake_available);
    ClassDB::bind_method(D_METHOD("is_design_handshake_available"), &IdeamSurfacesPlugin::is_design_handshake_available);
    ClassDB::bind_method(D_METHOD("is_characters_handshake_available"), &IdeamSurfacesPlugin::is_characters_handshake_available);
    ClassDB::bind_method(D_METHOD("is_tutorials_handshake_available"), &IdeamSurfacesPlugin::is_tutorials_handshake_available);
    ClassDB::bind_method(D_METHOD("is_tasks_handshake_available"), &IdeamSurfacesPlugin::is_tasks_handshake_available);

    ClassDB::bind_static_method("IdeamSurfacesPlugin", D_METHOD("undo_redo"), &IdeamSurfacesPlugin::get_static_undo_redo);
    ClassDB::bind_static_method("IdeamSurfacesPlugin", D_METHOD("create_undo_redo_wrapper"), &IdeamSurfacesPlugin::create_undo_redo_wrapper);
}

IdeamSurfacesPlugin::IdeamSurfacesPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamSurfacesPlugin::~IdeamSurfacesPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamSurfacesPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamSurfaces", true);
    register_to_ecosystem("WizardSettings", "IdeamSurfaces", godot::String(SURFACES_SETTINGS_PATH.data()));

    if (godot::EditorUndoRedoManager *ed_ur = get_undo_redo()) {
        ToolServiceHook ur_hook;
        ur_hook.service_id  = godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID);
        ur_hook.provider_id = godot::StringName("IdeamSurfaces");
        ur_hook.priority    = 5;
        ur_hook.service_ptr = ed_ur;
        ToolRegistry::get_singleton().register_service(std::move(ur_hook));
    }

    if (!surfaces_inspector_.is_valid()) {
        surfaces_inspector_.instantiate();
    }
    add_inspector_plugin(surfaces_inspector_);

    godot::Ref<ToolContext> ctx = get_or_create_plugin_tool_context();
    if (!surface_patch_gizmo_.is_valid()) {
        surface_patch_gizmo_.instantiate();
    }
    surface_patch_gizmo_->set_tool_context(ctx);
    register_ideam_gizmo(surface_patch_gizmo_);

    spatial_toolbar_ = memnew(IdeamSpatialToolbar);
    spatial_toolbar_->set_tool_context(ctx);
    spatial_toolbar_->add_mode_button(godot::StringName("isoparms"), "Isoparms", "View UV isoparm curves.", "surfaces.spatial_toolbar.isoparms");
    spatial_toolbar_->add_mode_button(godot::StringName("cage"), "Control Cage", "Edit NURBS control points in 3D.", "surfaces.spatial_toolbar.cage");
    spatial_toolbar_->add_mode_button(godot::StringName("normals"), "Normals", "Overlay surface normal needles.", "surfaces.spatial_toolbar.normals");
    spatial_toolbar_->set_active_mode(godot::StringName("cage"), false);
    spatial_toolbar_->connect("mode_changed", godot::Callable(this, "_on_surface_mode_changed"));
    spatial_toolbar_->set_visible(false);
    register_spatial_toolbar(spatial_toolbar_);

    _register_tools_and_workspace();

    add_tool_menu_item(TOOLS_MENU_COMPOSER_ITEM, godot::Callable(this, "open_surfaces_composer"));
}

void IdeamSurfacesPlugin::_exit_tree() {
    remove_tool_menu_item(TOOLS_MENU_COMPOSER_ITEM);

    _unregister_tools_and_workspace();

    ToolRegistry::get_singleton().unregister_provider_services(godot::StringName("IdeamSurfaces"));

    cleanup_ideam_spatial_registrations();
    spatial_toolbar_     = nullptr;
    selected_surface_id_ = 0u;
    surface_patch_gizmo_.unref();

    if (surfaces_inspector_.is_valid()) {
        remove_inspector_plugin(surfaces_inspector_);
        surfaces_inspector_.unref();
    }

    set_plugin_active("IdeamSurfaces", false);
}

void IdeamSurfacesPlugin::_on_surface_mode_changed(const godot::StringName &p_mode_id) {
    if (surface_patch_gizmo_.is_valid()) surface_patch_gizmo_->set_active_tool_mode(p_mode_id);
    if (selected_surface_id_ != 0u) {
        if (auto *n3d = godot::Object::cast_to<SurfaceMeshNode3D>(godot::ObjectDB::get_instance(selected_surface_id_))) {
            n3d->update_gizmos();
        }
    }
}

bool IdeamSurfacesPlugin::_handles(godot::Object *p_object) const {
    return godot::Object::cast_to<SurfaceMeshNode3D>(p_object) != nullptr;
}

void IdeamSurfacesPlugin::_edit(godot::Object *p_object) {
    auto *n3d = godot::Object::cast_to<SurfaceMeshNode3D>(p_object);
    selected_surface_id_ = n3d ? n3d->get_instance_id() : 0u;
}

void IdeamSurfacesPlugin::_make_visible(bool p_visible) {
    if (spatial_toolbar_) {
        spatial_toolbar_->set_visible(p_visible && selected_surface_id_ != 0u);
    }
}

void IdeamSurfacesPlugin::open_surfaces_composer() {
    SurfacesComposer::get_or_create_shared_composer();
}

void IdeamSurfacesPlugin::_register_tools_and_workspace() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(SurfacesComposer::WORKSPACE_ID);

    // 1. Register SurfacesComposer BridgeLauncher.
    reg.register_workspace_launcher({
        ws_id,
        "Surfaces Composer",
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) {
            if (SurfacesComposer *composer = SurfacesComposer::get_or_create_shared_composer()) {
                if (p_ctx.is_valid()) composer->set_tool_context(p_ctx);
                if (p_asset.is_valid()) composer->open_asset(p_asset);
            }
        }
    });

    // 2. Register Tier 1 DomainTool Control Factories.
    auto make_patch_ctrl = [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
        auto *ctrl = memnew(SurfacePatchControl);
        ctrl->bind_domain_asset(p_asset, p_ctx);
        return ctrl;
    };
    auto rebind_patch_ctrl = [](godot::Control *p_ctrl, const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) {
        if (auto *spc = godot::Object::cast_to<SurfacePatchControl>(p_ctrl)) {
            spc->bind_domain_asset(p_asset, p_ctx);
        }
    };

    reg.register_control({ws_id, "NurbsPatch3DResource",       "Patches",  "NURBS Patch",     UPDATE_ON_COMMIT, make_patch_ctrl, rebind_patch_ctrl});
    reg.register_control({ws_id, "CoonsPatch3DResource",       "Patches",  "Gordon/Coons",    UPDATE_ON_COMMIT, make_patch_ctrl, rebind_patch_ctrl});
    reg.register_control({ws_id, "LoftSurface3DResource",      "Patches",  "Loft / Ruled",    UPDATE_ON_COMMIT, make_patch_ctrl, rebind_patch_ctrl});
    reg.register_control({ws_id, "RevolveSurface3DResource",   "Patches",  "Revolve / Lathe", UPDATE_ON_COMMIT, make_patch_ctrl, rebind_patch_ctrl});
    reg.register_control({ws_id, "BirailSweepSurface3DResource", "Patches", "Birail Sweep",   UPDATE_ON_COMMIT, make_patch_ctrl, rebind_patch_ctrl});
    reg.register_control({ws_id, "SurfaceNetworkResource",     "Networks", "Surface Network", UPDATE_ON_COMMIT, make_patch_ctrl, rebind_patch_ctrl});

    // 3. Register ToolDescriptor Catalog Entries.
    auto add_desc = [&](const char *p_id, ToolTier p_tier, const char *p_name, const char *p_desc,
                        std::initializer_list<const char *> p_classes, std::initializer_list<const char *> p_tags) {
        godot::Ref<ToolDescriptor> d;
        d.instantiate();
        d->set_tool_id(godot::StringName(p_id));
        d->set_tier(p_tier);
        d->set_plugin_id("IdeamSurfaces");
        d->set_display_name(p_name);
        d->set_description(p_desc);
        godot::PackedStringArray cls;
        for (const char *c : p_classes) cls.append(c);
        d->set_handled_classes(cls);
        godot::PackedStringArray tgs;
        for (const char *t : p_tags) tgs.append(t);
        d->set_semantic_tags(tgs);
        d->set_help_topic_id(godot::StringName(p_id));
        reg.register_tool_descriptor(d);
    };

    add_desc("SurfacesComposer", TOOL_TIER_BRIDGE, "Surfaces Composer",
             "Context-aware ToolWorkspace hosting IdeamSurfaces DomainTools for NURBS patches, Gordon/Coons patches, CAD primitives, and watertight multi-patch networks.",
             {"SurfacePatchResource", "NurbsPatch3DResource", "CoonsPatch3DResource", "LoftSurface3DResource", "RevolveSurface3DResource", "BirailSweepSurface3DResource", "SurfaceNetworkResource"},
             {"surfaces", "nurbs", "coons", "gordon", "loft", "revolve", "birail", "workspace", "composer"});

    add_desc("SurfacePatchControl", TOOL_TIER_DOMAIN, "Surface Patch & UV Probe Control",
             "Interactive UV isoparm preview, LOD 0..3 quad-budget telemetry, and curvilinear sample_frame(u, v) probe.",
             {"SurfacePatchResource", "NurbsPatch3DResource", "CoonsPatch3DResource", "LoftSurface3DResource", "RevolveSurface3DResource", "BirailSweepSurface3DResource", "SurfaceNetworkResource"},
             {"surfaces", "uv", "lod", "quad_mesh", "frame"});

    add_desc("SurfacePatchGizmo", TOOL_TIER_DOMAIN, "3D Surface Patch Gizmo",
             "3D viewport gizmo rendering UV isoparms, optional normal needles, and Undo/Redo NURBS control-point drag handles.",
             {"SurfaceMeshNode3D"},
             {"surfaces", "gizmo", "viewport", "nurbs"});

    add_desc("SurfacesInspector", TOOL_TIER_DOMAIN, "Surfaces Inspector",
             "Inspector telemetry, IdeamUndoRedo injection, and Composer launcher for IdeamSurfaces resources and nodes.",
             {"SurfacePatchResource", "NurbsPatch3DResource", "CoonsPatch3DResource", "LoftSurface3DResource", "RevolveSurface3DResource", "BirailSweepSurface3DResource", "SurfaceNetworkResource", "SurfaceMeshNode3D"},
             {"surfaces", "inspector", "lod", "manifold"});
}

void IdeamSurfacesPlugin::_unregister_tools_and_workspace() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(SurfacesComposer::WORKSPACE_ID);
    reg.unregister_workspace_controls(ws_id);
    reg.unregister_workspace_launcher(ws_id);
    reg.unregister_plugin_tools("IdeamSurfaces");
}

godot::EditorUndoRedoManager *IdeamSurfacesPlugin::get_static_undo_redo() {
    if (singleton) {
        return singleton->get_undo_redo();
    }
    return nullptr;
}

godot::Ref<IdeamUndoRedo> IdeamSurfacesPlugin::create_undo_redo_wrapper() {
    godot::Ref<IdeamUndoRedo> ur;
    ur.instantiate();
    if (auto *editor_ur = get_static_undo_redo()) {
        ur->set_editor_undo_redo(editor_ur);
    }
    return ur;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
