#ifdef TOOLS_ENABLED

#include "godot/tiles/ideam_tiles_plugin.h"

#include "core/tasks/registration/ideam_task_registry.h"
#include "godot/geometry/ui/geometry_composer.h"
#include "godot/tiles/tiles_task_registration.h"
#include "godot/tiles/ui/composite_tiling_control.h"
#include "godot/tiles/ui/wallpaper_tiling_control.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

IdeamTilesPlugin *IdeamTilesPlugin::singleton = nullptr;

void IdeamTilesPlugin::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("get_plugin_domain_name"), &IdeamTilesPlugin::get_plugin_domain_name);
    godot::ClassDB::bind_method(godot::D_METHOD("register_task_domain_pack"), &IdeamTilesPlugin::register_task_domain_pack);
    godot::ClassDB::bind_method(godot::D_METHOD("is_geometry_handshake_available"), &IdeamTilesPlugin::is_geometry_handshake_available);
    godot::ClassDB::bind_method(godot::D_METHOD("is_splines_handshake_available"), &IdeamTilesPlugin::is_splines_handshake_available);
    godot::ClassDB::bind_method(godot::D_METHOD("is_tasks_handshake_available"), &IdeamTilesPlugin::is_tasks_handshake_available);
    godot::ClassDB::bind_method(godot::D_METHOD("is_games_handshake_available"), &IdeamTilesPlugin::is_games_handshake_available);

    godot::ClassDB::bind_static_method(
        "IdeamTilesPlugin",
        godot::D_METHOD("undo_redo"),
        &IdeamTilesPlugin::get_static_undo_redo
    );
    godot::ClassDB::bind_static_method(
        "IdeamTilesPlugin",
        godot::D_METHOD("create_undo_redo_wrapper"),
        &IdeamTilesPlugin::create_undo_redo_wrapper
    );
}

IdeamTilesPlugin::IdeamTilesPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamTilesPlugin::~IdeamTilesPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamTilesPlugin::_enter_tree() {
    validate_script_templates();

    const godot::Ref<ToolContext> ctx = get_or_create_plugin_tool_context();

    // 1. Ecosystem Handshake: Announce IdeamTiles is active & register TilesTaskDomainPack.
    set_plugin_active("IdeamTiles", true);
    register_to_ecosystem("WizardSettings", "IdeamTiles", godot::String(TILES_SETTINGS_PATH.data()));
    register_to_ecosystem("TaskManifests", "IdeamTiles", godot::String(TILES_TASK_MANIFEST_PATH));
    if (is_plugin_active("IdeamTasks")) {
        register_task_domain_pack();
    }

    auto &reg = ToolRegistry::get_singleton();

    // 1b. Publish neutral editor UndoRedo service hook for cycle-free inspector/resource resolution.
    if (godot::EditorUndoRedoManager *ed_ur = get_undo_redo()) {
        ToolServiceHook ur_hook;
        ur_hook.service_id  = godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID);
        ur_hook.provider_id = godot::StringName("IdeamTiles");
        ur_hook.priority    = 10;
        ur_hook.service_ptr = ed_ur;
        reg.register_service(std::move(ur_hook));
    }

    // 2. Instantiate and register Tiling Resource Inspector Plugins.
    wallpaper_tiling_inspector_.instantiate();
    wallpaper_tiling_inspector_->set_tool_context(ctx);
    add_inspector_plugin(wallpaper_tiling_inspector_);

    composite_tiling_inspector_.instantiate();
    composite_tiling_inspector_->set_tool_context(ctx);
    add_inspector_plugin(composite_tiling_inspector_);

    hyperbolic_tiling_inspector_.instantiate();
    hyperbolic_tiling_inspector_->set_tool_context(ctx);
    add_inspector_plugin(hyperbolic_tiling_inspector_);

    spherical_goldberg_inspector_.instantiate();
    spherical_goldberg_inspector_->set_tool_context(ctx);
    add_inspector_plugin(spherical_goldberg_inspector_);

    // 3. Instantiate and register trans-environment GeodesicPlanetGizmo.
    geodesic_planet_gizmo_.instantiate();
    geodesic_planet_gizmo_->set_tool_context(ctx);
    register_ideam_gizmo(geodesic_planet_gizmo_);

    // 4. Register Tiles Tier 1 Controls with GeometryComposer ("Tiles" tab).
    const godot::StringName ws_id(GeometryComposer::WORKSPACE_ID);

    reg.register_control({
        ws_id, "WallpaperTilingResource", "Tiles", "Wallpaper Tiling", UPDATE_ON_COMMIT,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            godot::Ref<WallpaperTilingResource> wt = p_asset;
            if (wt.is_null()) return nullptr;
            if (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid()) wt->set_undo_redo(p_ctx->get_undo_redo());
            auto *ctrl = memnew(WallpaperTilingControl);
            ctrl->set_wallpaper_tiling(wt);
            return ctrl;
        },
        nullptr,
        {},
        godot::StringName(),
        {},
        godot::StringName("IdeamTiles")
    });

    reg.register_control({
        ws_id, "CompositeTilingResource", "Tiles", "Composite Tiling", UPDATE_ON_COMMIT,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            godot::Ref<CompositeTilingResource> ct = p_asset;
            if (ct.is_null()) return nullptr;
            if (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid()) ct->set_undo_redo(p_ctx->get_undo_redo());
            auto *ctrl = memnew(CompositeTilingControl);
            ctrl->set_composite_tiling(ct);
            return ctrl;
        },
        nullptr,
        {},
        godot::StringName(),
        {},
        godot::StringName("IdeamTiles")
    });

    reg.register_control({
        ws_id, "HyperbolicPoincareTilingResource", "Tiles", "Hyperbolic Poincare", UPDATE_ON_COMMIT,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            godot::Ref<HyperbolicPoincareTilingResource> hp = p_asset;
            if (hp.is_null()) return nullptr;
            godot::Ref<IdeamUndoRedo> ur = (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid())
                ? p_ctx->get_undo_redo()
                : IdeamTilesPlugin::create_undo_redo_wrapper();
            hp->set_undo_redo(ur);
            auto *ctrl = memnew(HyperbolicPoincareTilingControl);
            ctrl->set_undo_redo(ur);
            ctrl->set_tiling_resource(hp);
            return ctrl;
        },
        nullptr,
        {},
        godot::StringName(),
        {},
        godot::StringName("IdeamTiles")
    });

    reg.register_control({
        ws_id, "SphericalGoldbergPolyhedronResource", "Tiles", "Spherical Goldberg", UPDATE_ON_COMMIT,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            godot::Ref<SphericalGoldbergPolyhedronResource> sg = p_asset;
            if (sg.is_null()) return nullptr;
            godot::Ref<IdeamUndoRedo> ur = (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid())
                ? p_ctx->get_undo_redo()
                : IdeamTilesPlugin::create_undo_redo_wrapper();
            sg->set_undo_redo(ur);
            auto *ctrl = memnew(SphericalGoldbergControl);
            ctrl->set_undo_redo(ur);
            ctrl->set_goldberg_resource(sg);
            return ctrl;
        },
        nullptr,
        {},
        godot::StringName(),
        {},
        godot::StringName("IdeamTiles")
    });
}

void IdeamTilesPlugin::_exit_tree() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(GeometryComposer::WORKSPACE_ID);

    reg.unregister_service(godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID), godot::StringName("IdeamTiles"));
    reg.unregister_class(ws_id, "WallpaperTilingResource");
    reg.unregister_class(ws_id, "CompositeTilingResource");
    reg.unregister_class(ws_id, "HyperbolicPoincareTilingResource");
    reg.unregister_class(ws_id, "SphericalGoldbergPolyhedronResource");
    reg.unregister_all_for_plugin("IdeamTiles");

    cleanup_ideam_spatial_registrations();
    geodesic_planet_gizmo_.unref();

    if (spherical_goldberg_inspector_.is_valid()) {
        remove_inspector_plugin(spherical_goldberg_inspector_);
        spherical_goldberg_inspector_.unref();
    }
    if (hyperbolic_tiling_inspector_.is_valid()) {
        remove_inspector_plugin(hyperbolic_tiling_inspector_);
        hyperbolic_tiling_inspector_.unref();
    }
    if (composite_tiling_inspector_.is_valid()) {
        remove_inspector_plugin(composite_tiling_inspector_);
        composite_tiling_inspector_.unref();
    }
    if (wallpaper_tiling_inspector_.is_valid()) {
        remove_inspector_plugin(wallpaper_tiling_inspector_);
        wallpaper_tiling_inspector_.unref();
    }

    set_plugin_active("IdeamTiles", false);
    if (auto *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        task_reg->set_domain_pack_active(TILES_TASK_DOMAIN_NAME, false);
    }

    IdeamEditorPlugin::_exit_tree();
}

void IdeamTilesPlugin::register_task_domain_pack() {
    if (auto *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        if (!task_reg->has_domain_pack(TILES_TASK_DOMAIN_NAME)) {
            register_tiles_task_domain();
        }
        task_reg->set_domain_pack_active(TILES_TASK_DOMAIN_NAME, true);
    }
}

godot::EditorUndoRedoManager *IdeamTilesPlugin::get_static_undo_redo() {
    if (singleton) {
        return singleton->get_undo_redo();
    }
    return nullptr;
}

godot::Ref<IdeamUndoRedo> IdeamTilesPlugin::create_undo_redo_wrapper() {
    godot::Ref<IdeamUndoRedo> ur;
    ur.instantiate();
    if (godot::EditorUndoRedoManager *ed_ur = get_static_undo_redo()) {
        ur->set_editor_undo_redo(ed_ur);
    }
    return ur;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
