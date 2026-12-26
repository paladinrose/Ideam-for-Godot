#ifdef TOOLS_ENABLED

#include "godot/geometry/ideam_geometry_plugin.h"

#include "core/tasks/registration/ideam_task_registry.h"
#include "godot/geometry/geometry_resource.h"
#include "godot/geometry/geometry_task_registration.h"
#include "godot/geometry/sdf_volume_node_3d.h"
#include "godot/geometry/ui/geometry_composer.h"
#include "godot/geometry/ui/polygon_2d_control.h"
#include "godot/geometry/ui/sdf_field_editor_control.h"
#include "godot/geometry/ui/sdf_grid_2d_canvas.h"
#include "godot/geometry/ui/tensor_field_2d_canvas.h"
#include "godot/geometry/ui/vector_graphic_editor_control.h"
#include "godot/geometry/ui/voronoi_2d_canvas.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>

namespace ideam::godot_ext {

IdeamGeometryPlugin *IdeamGeometryPlugin::singleton = nullptr;

void IdeamGeometryPlugin::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("get_plugin_domain_name"), &IdeamGeometryPlugin::get_plugin_domain_name);
    ClassDB::bind_method(D_METHOD("register_task_domain_pack"), &IdeamGeometryPlugin::register_task_domain_pack);
    ClassDB::bind_method(D_METHOD("is_splines_handshake_available"), &IdeamGeometryPlugin::is_splines_handshake_available);
    ClassDB::bind_method(D_METHOD("is_tiles_handshake_available"), &IdeamGeometryPlugin::is_tiles_handshake_available);
    ClassDB::bind_method(D_METHOD("is_tasks_handshake_available"), &IdeamGeometryPlugin::is_tasks_handshake_available);
    ClassDB::bind_method(D_METHOD("is_cymatics_handshake_available"), &IdeamGeometryPlugin::is_cymatics_handshake_available);

    ClassDB::bind_static_method(
        "IdeamGeometryPlugin",
        D_METHOD("undo_redo"),
        &IdeamGeometryPlugin::get_static_undo_redo
    );
    ClassDB::bind_static_method(
        "IdeamGeometryPlugin",
        D_METHOD("create_undo_redo_wrapper"),
        &IdeamGeometryPlugin::create_undo_redo_wrapper
    );
}

IdeamGeometryPlugin::IdeamGeometryPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamGeometryPlugin::~IdeamGeometryPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamGeometryPlugin::_enter_tree() {
    validate_script_templates();

    const godot::Ref<ToolContext> shared_ctx = get_or_create_plugin_tool_context();

    // 1. Ecosystem Handshake: Announce IdeamGeometry is active and register GeometryTaskDomainPack.
    set_plugin_active("IdeamGeometry", true);
    register_to_ecosystem("WizardSettings", "IdeamGeometry", godot::String(GEOMETRY_SETTINGS_PATH.data()));
    register_to_ecosystem("TaskManifests", "IdeamGeometry", godot::String(GEOMETRY_TASK_MANIFEST_PATH));
    if (is_plugin_active("IdeamTasks")) {
        register_task_domain_pack();
    }

    auto &reg = ToolRegistry::get_singleton();

    // 1b. Publish neutral editor UndoRedo service hook for cycle-free inspector/resource resolution.
    if (godot::EditorUndoRedoManager *ed_ur = get_undo_redo()) {
        ToolServiceHook ur_hook;
        ur_hook.service_id  = godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID);
        ur_hook.provider_id = godot::StringName("IdeamGeometry");
        ur_hook.priority    = 10;
        ur_hook.service_ptr = ed_ur;
        reg.register_service(std::move(ur_hook));
    }

    // 2. Register shared Geometry Resource Inspectors and Gizmos.
    polygon_2d_inspector.instantiate();
    polygon_2d_inspector->set_tool_context(shared_ctx);
    add_inspector_plugin(polygon_2d_inspector);

    voronoi_2d_inspector.instantiate();
    voronoi_2d_inspector->set_tool_context(shared_ctx);
    add_inspector_plugin(voronoi_2d_inspector);

    sdf_grid_2d_inspector.instantiate();
    sdf_grid_2d_inspector->set_tool_context(shared_ctx);
    add_inspector_plugin(sdf_grid_2d_inspector);

    tensor_field_2d_inspector.instantiate();
    tensor_field_2d_inspector->set_tool_context(shared_ctx);
    add_inspector_plugin(tensor_field_2d_inspector);

    sdf_field_inspector_.instantiate();
    sdf_field_inspector_->set_tool_context(shared_ctx);
    add_inspector_plugin(sdf_field_inspector_);

    sdf_volume_inspector_.instantiate();
    sdf_volume_inspector_->set_tool_context(shared_ctx);
    add_inspector_plugin(sdf_volume_inspector_);

    impostor_atlas_inspector_.instantiate();
    impostor_atlas_inspector_->set_tool_context(shared_ctx);
    add_inspector_plugin(impostor_atlas_inspector_);

    vector_graphic_inspector_.instantiate();
    vector_graphic_inspector_->set_tool_context(shared_ctx);
    add_inspector_plugin(vector_graphic_inspector_);

    paged_vector_tile_inspector_.instantiate();
    paged_vector_tile_inspector_->set_tool_context(shared_ctx);
    add_inspector_plugin(paged_vector_tile_inspector_);

    projector_gizmo_.instantiate();
    projector_gizmo_->set_tool_context(shared_ctx);
    register_ideam_gizmo(projector_gizmo_);

    sdf_volume_gizmo_.instantiate();
    sdf_volume_gizmo_->set_tool_context(shared_ctx);
    register_ideam_gizmo(sdf_volume_gizmo_);

    sdf_volume_toolbar_ = memnew(SDFVolumeViewportToolbar);
    sdf_volume_toolbar_->set_tool_context(shared_ctx);
    sdf_volume_toolbar_->set_visible(false);
    register_spatial_toolbar(sdf_volume_toolbar_);

    // 3. Register Geometry Tier 1 Controls with GeometryComposer ("General" tab).
    const godot::StringName ws_id(GeometryComposer::WORKSPACE_ID);

    reg.register_workspace_launcher({
        ws_id,
        "Geometry Composer",
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) {
            if (GeometryComposer *composer = GeometryComposer::get_or_create_shared_composer()) {
                if (p_ctx.is_valid()) composer->set_tool_context(p_ctx);
                composer->open_asset(p_asset);
            }
        }
    });

    reg.register_control({
        ws_id, "Polygon2DResource", "General", "2D Polygon", UPDATE_ON_COMMIT,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            godot::Ref<Polygon2DResource> poly = p_asset;
            if (poly.is_null()) return nullptr;
            if (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid()) poly->set_undo_redo(p_ctx->get_undo_redo());
            auto *ctrl = memnew(Polygon2DControl);
            ctrl->set_polygon_resource(poly);
            return ctrl;
        },
        nullptr,
        {},
        godot::StringName(),
        {},
        godot::StringName("IdeamGeometry")
    });

    reg.register_control({
        ws_id, "VoronoiDiagram2DResource", "General", "Voronoi 2D", UPDATE_ON_COMMIT,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            godot::Ref<VoronoiDiagram2DResource> vor = p_asset;
            if (vor.is_null()) return nullptr;
            if (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid()) vor->set_undo_redo(p_ctx->get_undo_redo());
            auto *ctrl = memnew(Voronoi2DControl);
            ctrl->set_voronoi_resource(vor);
            return ctrl;
        },
        nullptr,
        {},
        godot::StringName(),
        {},
        godot::StringName("IdeamGeometry")
    });

    reg.register_control({
        ws_id, "SDFGrid2DResource", "General", "SDF Grid 2D", UPDATE_ON_COMMIT,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            godot::Ref<SDFGrid2DResource> sdf = p_asset;
            if (sdf.is_null()) return nullptr;
            if (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid()) sdf->set_undo_redo(p_ctx->get_undo_redo());
            auto *ctrl = memnew(SDFGrid2DControl);
            ctrl->set_sdf_grid_resource(sdf);
            return ctrl;
        },
        nullptr,
        {},
        godot::StringName(),
        {},
        godot::StringName("IdeamGeometry")
    });

    reg.register_control({
        ws_id, "TensorField2DResource", "General", "Tensor Field 2D", UPDATE_ON_COMMIT,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            godot::Ref<TensorField2DResource> tf = p_asset;
            if (tf.is_null()) return nullptr;
            if (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid()) tf->set_undo_redo(p_ctx->get_undo_redo());
            auto *ctrl = memnew(TensorField2DControl);
            ctrl->set_custom_minimum_size(godot::Vector2(0.0f, 360.0f));
            ctrl->set_geometry_resource(tf);
            return ctrl;
        },
        nullptr,
        {},
        godot::StringName(),
        {},
        godot::StringName("IdeamGeometry")
    });

    reg.register_control({
        ws_id, "SDFFieldResource", "General", "SDF Field 3D", UPDATE_ON_COMMIT,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            godot::Ref<SDFFieldResource> sdf = p_asset;
            if (sdf.is_null()) return nullptr;
            if (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid()) sdf->set_undo_redo(p_ctx->get_undo_redo());
            auto *ctrl = memnew(SDFFieldEditorControl);
            ctrl->set_custom_minimum_size(godot::Vector2(0.0f, 360.0f));
            ctrl->bind_domain_asset(sdf, p_ctx);
            return ctrl;
        },
        nullptr,
        {},
        godot::StringName(),
        {},
        godot::StringName("IdeamGeometry")
    });

    reg.register_control({
        ws_id, "VectorGraphicResource", "General", "2D Vector / Icon", UPDATE_ON_COMMIT,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            godot::Ref<VectorGraphicResource> vg = p_asset;
            if (vg.is_null()) return nullptr;
            if (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid()) vg->set_undo_redo(p_ctx->get_undo_redo());
            auto *ctrl = memnew(VectorGraphicEditorControl);
            ctrl->set_custom_minimum_size(godot::Vector2(0.0f, 360.0f));
            ctrl->bind_domain_asset(vg, p_ctx);
            return ctrl;
        },
        nullptr,
        {},
        godot::StringName(),
        {},
        godot::StringName("IdeamGeometry")
    });

    // Register CSGPolygonNode2D in ToolRegistry so Tools & IdeamTutorials discover it.
    {
        godot::Ref<ToolDescriptor> csg_desc;
        csg_desc.instantiate();
        csg_desc->set_tool_id("CSGPolygonNode2D");
        csg_desc->set_tier(TOOL_TIER_DOMAIN);
        csg_desc->set_plugin_id("IdeamGeometry");
        csg_desc->set_display_name("CSG Polygon 2D Hierarchy Builder");
        csg_desc->set_description(
            "SceneTree hierarchical 2D polygon and Spline2D CSG builder supporting Combine (Union), "
            "Subtract (Difference), Intersection, and Non-Intersection (XOR) with decoupled output "
            "sync to Polygon2DResource for 2D renderers, Controls, or Geometry2DProjector3D."
        );
        csg_desc->set_handled_classes(godot::PackedStringArray({"CSGPolygonNode2D", "Polygon2DResource", "Spline2DResource"}));
        csg_desc->set_semantic_tags(godot::PackedStringArray({"geometry", "csg", "polygon", "spline", "boolean", "hierarchy"}));
        csg_desc->set_help_topic_id("CSGPolygonNode2D");
        reg.register_tool_descriptor(csg_desc);
    }
}

void IdeamGeometryPlugin::_exit_tree() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(GeometryComposer::WORKSPACE_ID);

    reg.unregister_service(godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID), godot::StringName("IdeamGeometry"));
    reg.unregister_class(ws_id, "Polygon2DResource");
    reg.unregister_class(ws_id, "VoronoiDiagram2DResource");
    reg.unregister_class(ws_id, "SDFGrid2DResource");
    reg.unregister_class(ws_id, "TensorField2DResource");
    reg.unregister_class(ws_id, "SDFFieldResource");
    reg.unregister_class(ws_id, "VectorGraphicResource");
    reg.unregister_workspace_launcher(ws_id);
    reg.unregister_all_for_plugin("IdeamGeometry");

    cleanup_ideam_spatial_registrations();
    sdf_volume_toolbar_ = nullptr;
    selected_sdf_volume_id_ = 0u;
    brush_stroke_active_ = false;
    sdf_volume_gizmo_.unref();
    projector_gizmo_.unref();

    if (paged_vector_tile_inspector_.is_valid()) {
        remove_inspector_plugin(paged_vector_tile_inspector_);
        paged_vector_tile_inspector_.unref();
    }
    if (vector_graphic_inspector_.is_valid()) {
        remove_inspector_plugin(vector_graphic_inspector_);
        vector_graphic_inspector_.unref();
    }
    if (impostor_atlas_inspector_.is_valid()) {
        remove_inspector_plugin(impostor_atlas_inspector_);
        impostor_atlas_inspector_.unref();
    }
    if (sdf_volume_inspector_.is_valid()) {
        remove_inspector_plugin(sdf_volume_inspector_);
        sdf_volume_inspector_.unref();
    }
    if (sdf_field_inspector_.is_valid()) {
        remove_inspector_plugin(sdf_field_inspector_);
        sdf_field_inspector_.unref();
    }
    if (tensor_field_2d_inspector.is_valid()) {
        remove_inspector_plugin(tensor_field_2d_inspector);
        tensor_field_2d_inspector.unref();
    }
    if (sdf_grid_2d_inspector.is_valid()) {
        remove_inspector_plugin(sdf_grid_2d_inspector);
        sdf_grid_2d_inspector.unref();
    }
    if (voronoi_2d_inspector.is_valid()) {
        remove_inspector_plugin(voronoi_2d_inspector);
        voronoi_2d_inspector.unref();
    }
    if (polygon_2d_inspector.is_valid()) {
        remove_inspector_plugin(polygon_2d_inspector);
        polygon_2d_inspector.unref();
    }

    set_plugin_active("IdeamGeometry", false);
    if (auto *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        task_reg->set_domain_pack_active(GEOMETRY_TASK_DOMAIN_NAME, false);
    }

    IdeamEditorPlugin::_exit_tree();
}

bool IdeamGeometryPlugin::_handles(godot::Object *p_object) const {
    return godot::Object::cast_to<SDFVolumeNode3D>(p_object) != nullptr;
}

void IdeamGeometryPlugin::_edit(godot::Object *p_object) {
    if (brush_stroke_active_ && selected_sdf_volume_id_ != 0u) {
        if (auto *old_vol = godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(selected_sdf_volume_id_))) {
            if (auto f = old_vol->get_sdf_field(); f.is_valid()) {
                f->commit_undo_transaction();
            }
        }
        brush_stroke_active_ = false;
    }
    if (auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(p_object)) {
        selected_sdf_volume_id_ = vol->get_instance_id();
        if (sdf_volume_toolbar_) {
            sdf_volume_toolbar_->bind_volume(vol);
        }
    } else {
        selected_sdf_volume_id_ = 0u;
        brush_stroke_active_ = false;
        if (sdf_volume_toolbar_) {
            sdf_volume_toolbar_->bind_volume(nullptr);
        }
    }
}

void IdeamGeometryPlugin::_make_visible(bool p_visible) {
    if (sdf_volume_toolbar_) {
        sdf_volume_toolbar_->set_visible(p_visible && selected_sdf_volume_id_ != 0u);
    }
    if (!p_visible) {
        if (brush_stroke_active_ && selected_sdf_volume_id_ != 0u) {
            if (auto *old_vol = godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(selected_sdf_volume_id_))) {
                if (auto f = old_vol->get_sdf_field(); f.is_valid()) {
                    f->commit_undo_transaction();
                }
            }
        }
        brush_stroke_active_ = false;
    }
}

int32_t IdeamGeometryPlugin::_forward_3d_gui_input(
    godot::Camera3D *p_viewport_camera,
    const godot::Ref<godot::InputEvent> &p_event
) {
    auto *vol = (selected_sdf_volume_id_ != 0u)
        ? godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(selected_sdf_volume_id_))
        : nullptr;
    if (!vol || !p_viewport_camera || p_event.is_null()) {
        return AFTER_GUI_INPUT_PASS;
    }

    const int32_t gizmo_res = forward_gizmos_3d_gui_input(p_viewport_camera, p_event, vol);
    if (gizmo_res != AFTER_GUI_INPUT_PASS) {
        return gizmo_res;
    }

    auto field = vol->get_sdf_field();
    if (field.is_null() || !sdf_volume_toolbar_) {
        return AFTER_GUI_INPUT_PASS;
    }

    const godot::StringName mode = sdf_volume_toolbar_->get_active_mode();
    const bool is_carve = (mode == godot::StringName("sculpt_carve"));
    const bool is_add   = (mode == godot::StringName("sculpt_add"));

    auto *mb = godot::Object::cast_to<godot::InputEventMouseButton>(p_event.ptr());
    auto *mm = godot::Object::cast_to<godot::InputEventMouseMotion>(p_event.ptr());

    if (is_carve || is_add) {
        if (mb && mb->get_button_index() == godot::MOUSE_BUTTON_LEFT) {
            if (mb->is_alt_pressed()) {
                brush_stroke_active_ = false;
                return AFTER_GUI_INPUT_PASS;
            }
            if (!mb->is_pressed()) {
                if (brush_stroke_active_) {
                    brush_stroke_active_ = false;
                    field->commit_undo_transaction();
                }
                return AFTER_GUI_INPUT_STOP;
            }
            const godot::Vector2 sp = mb->get_position();
            const godot::Transform3D inv_gt = vol->get_global_transform().affine_inverse();
            const godot::Vector3 ro = inv_gt.xform(p_viewport_camera->project_ray_origin(sp));
            const godot::Vector3 rd = inv_gt.basis.xform(p_viewport_camera->project_ray_normal(sp)).normalized();
            const godot::Dictionary hit = field->raycast_local(ro, rd);
            if (static_cast<bool>(hit["hit"])) {
                const godot::Vector3 hp(hit["position"]);
                const float r = sdf_volume_toolbar_->get_brush_radius();
                const float k = sdf_volume_toolbar_->get_smooth_k();
                field->begin_undo_transaction(is_carve ? "Sculpt Carve SDF" : "Sculpt Add SDF");
                if (is_carve) vol->carve_sphere(hp, r, k, 0);
                else vol->add_delta_sphere(hp, r, k, 0);
                last_brush_hit_local_ = hp;
                brush_stroke_active_ = true;
                return AFTER_GUI_INPUT_STOP;
            }
            return AFTER_GUI_INPUT_PASS;
        }
        if (mm && brush_stroke_active_ && !mm->is_alt_pressed()) {
            const godot::Vector2 sp = mm->get_position();
            const godot::Transform3D inv_gt = vol->get_global_transform().affine_inverse();
            const godot::Vector3 ro = inv_gt.xform(p_viewport_camera->project_ray_origin(sp));
            const godot::Vector3 rd = inv_gt.basis.xform(p_viewport_camera->project_ray_normal(sp)).normalized();
            const godot::Dictionary hit = field->raycast_local(ro, rd);
            if (static_cast<bool>(hit["hit"])) {
                const godot::Vector3 hp(hit["position"]);
                const float r = sdf_volume_toolbar_->get_brush_radius();
                const float k = sdf_volume_toolbar_->get_smooth_k();
                if (hp.distance_to(last_brush_hit_local_) >= r * 0.4f) {
                    if (is_carve) vol->carve_sphere(hp, r, k, 0);
                    else vol->add_delta_sphere(hp, r, k, 0);
                    last_brush_hit_local_ = hp;
                }
                return AFTER_GUI_INPUT_STOP;
            }
        }
    } else if (mb && mb->get_button_index() == godot::MOUSE_BUTTON_LEFT && mb->is_pressed() &&
               !mb->is_shift_pressed() && !mb->is_ctrl_pressed() && !mb->is_alt_pressed()) {
        const godot::Vector2 sp = mb->get_position();
        const godot::Transform3D inv_gt = vol->get_global_transform().affine_inverse();
        const godot::Vector3 ro = inv_gt.xform(p_viewport_camera->project_ray_origin(sp));
        const godot::Vector3 rd = inv_gt.basis.xform(p_viewport_camera->project_ray_normal(sp)).normalized();
        const godot::Dictionary hit = field->raycast_local(ro, rd);
        if (static_cast<bool>(hit["hit"])) {
            const int layer_idx = static_cast<int>(hit["layer_index"]);
            if (layer_idx >= 0) {
                vol->set_selected_layer_index(layer_idx);
            }
        }
    }

    return AFTER_GUI_INPUT_PASS;
}

void IdeamGeometryPlugin::register_task_domain_pack() {
    if (auto *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        if (!task_reg->has_domain_pack(GEOMETRY_TASK_DOMAIN_NAME)) {
            register_geometry_task_domain();
        }
        task_reg->set_domain_pack_active(GEOMETRY_TASK_DOMAIN_NAME, true);
    }
}

godot::EditorUndoRedoManager *IdeamGeometryPlugin::get_static_undo_redo() {
    if (singleton) {
        return singleton->get_undo_redo();
    }
    return nullptr;
}

godot::Ref<IdeamUndoRedo> IdeamGeometryPlugin::create_undo_redo_wrapper() {
    godot::Ref<IdeamUndoRedo> ur;
    ur.instantiate();
    if (godot::EditorUndoRedoManager *ed_ur = get_static_undo_redo()) {
        ur->set_editor_undo_redo(ed_ur);
    }
    return ur;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
