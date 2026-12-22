#include "godot/gizmos/ideam_gizmo_backend.h"

#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

#include <algorithm>
#include <limits>

namespace ideam::godot_ext {

namespace {

godot::BitField<godot::KeyModifierMask> extract_modifiers(const godot::Ref<godot::InputEvent> &p_event) {
    godot::BitField<godot::KeyModifierMask> mods = 0;
    if (auto *iwm = godot::Object::cast_to<godot::InputEventWithModifiers>(p_event.ptr())) {
        if (iwm->is_shift_pressed()) mods.set_flag(godot::KEY_MASK_SHIFT);
        if (iwm->is_ctrl_pressed()) mods.set_flag(godot::KEY_MASK_CTRL);
        if (iwm->is_alt_pressed()) mods.set_flag(godot::KEY_MASK_ALT);
        if (iwm->is_meta_pressed()) mods.set_flag(godot::KEY_MASK_META);
    }
    return mods;
}

GizmoRay make_ray_from_camera(godot::Camera3D *p_camera, const godot::Vector2 &p_screen_pos) {
    GizmoRay ray{};
    ray.camera     = p_camera;
    ray.screen_pos = p_screen_pos;
    if (p_camera) {
        ray.origin = p_camera->project_ray_origin(p_screen_pos);
        ray.normal = p_camera->project_ray_normal(p_screen_pos);
    }
    return ray;
}

} // namespace

// ============================================================================
// IdeamEditorGizmoAdapter (Context 1 — Godot Editor 3D Viewport)
// ============================================================================

#ifdef TOOLS_ENABLED

void IdeamEditorGizmoAdapter::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_ideam_gizmo", "gizmo"), &IdeamEditorGizmoAdapter::set_ideam_gizmo);
    ClassDB::bind_method(D_METHOD("get_ideam_gizmo"), &IdeamEditorGizmoAdapter::get_ideam_gizmo);
    ClassDB::bind_method(D_METHOD("set_style_resolver", "resolver"), &IdeamEditorGizmoAdapter::set_style_resolver);
    ClassDB::bind_method(D_METHOD("get_style_resolver"), &IdeamEditorGizmoAdapter::get_style_resolver);
    ClassDB::bind_method(D_METHOD("request_redraw"), &IdeamEditorGizmoAdapter::request_redraw);
    ClassDB::bind_method(D_METHOD("_on_gizmo_redraw_requested"), &IdeamEditorGizmoAdapter::_on_gizmo_redraw_requested);
}

IdeamEditorGizmoAdapter::~IdeamEditorGizmoAdapter() {
    if (gizmo_.is_valid()) {
        const godot::Callable cb(this, "_on_gizmo_redraw_requested");
        if (gizmo_->is_connected("redraw_requested", cb)) {
            gizmo_->disconnect("redraw_requested", cb);
        }
    }
    _disconnect_style_resolver();
}

void IdeamEditorGizmoAdapter::_disconnect_style_resolver() {
    if (style_resolver_.is_valid()) {
        const godot::Callable cb(this, "_on_gizmo_redraw_requested");
        if (style_resolver_->is_connected("style_invalidated", cb)) {
            style_resolver_->disconnect("style_invalidated", cb);
        }
    }
}

void IdeamEditorGizmoAdapter::_connect_style_resolver() {
    if (style_resolver_.is_valid()) {
        const godot::Callable cb(this, "_on_gizmo_redraw_requested");
        if (!style_resolver_->is_connected("style_invalidated", cb)) {
            style_resolver_->connect("style_invalidated", cb);
        }
    }
}

void IdeamEditorGizmoAdapter::_ensure_initialized() {
    if (style_resolver_.is_null()) {
        style_resolver_.instantiate();
        _connect_style_resolver();
    }
    if (!handle_material_created_) {
        create_handle_material("ideam_handles");
        handle_material_created_ = true;
    }
}

void IdeamEditorGizmoAdapter::set_ideam_gizmo(const godot::Ref<IdeamGizmo> &p_gizmo) {
    _ensure_initialized();
    const godot::Callable cb(this, "_on_gizmo_redraw_requested");
    if (gizmo_.is_valid() && gizmo_->is_connected("redraw_requested", cb)) {
        gizmo_->disconnect("redraw_requested", cb);
    }
    gizmo_ = p_gizmo;
    if (gizmo_.is_valid()) {
        if (style_resolver_.is_valid()) {
            style_resolver_->set_tool_context(gizmo_->get_tool_context());
        }
        if (!gizmo_->is_connected("redraw_requested", cb)) {
            gizmo_->connect("redraw_requested", cb);
        }
    }
    request_redraw();
}

void IdeamEditorGizmoAdapter::set_style_resolver(const godot::Ref<IdeamGizmoStyleResolver> &p_resolver) {
    if (style_resolver_ == p_resolver && style_resolver_.is_valid()) {
        return;
    }
    _disconnect_style_resolver();
    style_resolver_ = p_resolver;
    if (style_resolver_.is_null()) {
        style_resolver_.instantiate();
    }
    if (gizmo_.is_valid()) {
        style_resolver_->set_tool_context(gizmo_->get_tool_context());
    }
    _connect_style_resolver();
    _ensure_initialized();
    request_redraw();
}

godot::Ref<IdeamGizmoStyleResolver> IdeamEditorGizmoAdapter::get_style_resolver() {
    _ensure_initialized();
    return style_resolver_;
}

void IdeamEditorGizmoAdapter::request_redraw() {
    if (last_target_id_ != 0u) {
        if (godot::Object *obj = godot::ObjectDB::get_instance(last_target_id_)) {
            if (auto *node = godot::Object::cast_to<godot::Node3D>(obj)) {
                node->update_gizmos();
            }
        }
    }
}

void IdeamEditorGizmoAdapter::_on_gizmo_redraw_requested() {
    request_redraw();
}

int32_t IdeamEditorGizmoAdapter::forward_3d_gui_input(
        godot::Camera3D *p_camera,
        const godot::Ref<godot::InputEvent> &p_event,
        godot::Node3D *p_selected_node) {
    (void)p_camera;
    if (!gizmo_.is_valid() || !gizmo_->is_enabled() || !p_selected_node || !gizmo_->can_handle(p_selected_node)) {
        return 0; // EditorPlugin::AFTER_GUI_INPUT_PASS
    }
    last_target_id_ = p_selected_node->get_instance_id();

    const auto mods = extract_modifiers(p_event);
    if (mods != last_modifiers_) {
        last_modifiers_ = mods;
        if (gizmo_->on_modifier_state_changed(p_selected_node, mods)) {
            p_selected_node->update_gizmos();
        }
    }
    return 0;
}

bool IdeamEditorGizmoAdapter::_has_gizmo(godot::Node3D *p_for_node_3d) const {
    return gizmo_.is_valid() && gizmo_->is_enabled() && gizmo_->can_handle(p_for_node_3d);
}

godot::String IdeamEditorGizmoAdapter::_get_gizmo_name() const {
    return gizmo_.is_valid() ? gizmo_->get_gizmo_name() : godot::String("IdeamEditorGizmoAdapter");
}

int32_t IdeamEditorGizmoAdapter::_get_priority() const {
    return gizmo_.is_valid() ? gizmo_->get_priority() : 0;
}

void IdeamEditorGizmoAdapter::_redraw(const godot::Ref<godot::EditorNode3DGizmo> &p_gizmo) {
    _ensure_initialized();
    p_gizmo->clear();
    if (!gizmo_.is_valid() || !gizmo_->is_enabled()) {
        return;
    }

    auto *node = p_gizmo->get_node_3d();
    if (!node) {
        return;
    }
    last_target_id_ = node->get_instance_id();

    if (style_resolver_.is_valid()) {
        style_resolver_->set_tool_context(gizmo_->get_tool_context());
    }

    GizmoViewState view{};
    view.is_editor_context = true;
    view.active_handle_id  = drag_active_ ? active_handle_id_ : -1;
    view.modifiers         = last_modifiers_;
    view.active_tool_mode  = gizmo_->get_active_tool_mode();

    IdeamGizmoDrawList draw_list;
    gizmo_->build_draw_list(node, draw_list, view);

    // 1. Submit line batches
    for (const auto &batch : draw_list.line_batches()) {
        if (batch.points.size() < 2) {
            continue;
        }
        const ResolvedGizmoStyle style = style_resolver_->resolve_style(
                batch.role, batch.state_flags, HANDLE_SHAPE_SPHERE, batch.depth_test);
        p_gizmo->add_lines(batch.points, style.material);
    }

    // 2. Submit meshes
    for (const auto &mcmd : draw_list.meshes()) {
        if (mcmd.mesh.is_null()) {
            continue;
        }
        const ResolvedGizmoStyle style = style_resolver_->resolve_style(
                mcmd.role, mcmd.state_flags, HANDLE_SHAPE_SPHERE, mcmd.depth_test);
        p_gizmo->add_mesh(mcmd.mesh, style.material, mcmd.transform);
    }

    // 3. Submit interactive handles (split primary vs. secondary)
    godot::PackedVector3Array primary_pts;
    godot::PackedInt32Array primary_ids;
    godot::PackedVector3Array secondary_pts;
    godot::PackedInt32Array secondary_ids;

    for (const auto &h : draw_list.handles()) {
        if (h.secondary) {
            secondary_pts.append(h.position);
            secondary_ids.append(h.id);
        } else {
            primary_pts.append(h.position);
            primary_ids.append(h.id);
        }
    }

    godot::Ref<godot::StandardMaterial3D> handle_mat = get_material("ideam_handles", p_gizmo);
    if (!primary_pts.is_empty()) {
        p_gizmo->add_handles(primary_pts, handle_mat, primary_ids, false, false);
    }
    if (!secondary_pts.is_empty()) {
        p_gizmo->add_handles(secondary_pts, handle_mat, secondary_ids, false, true);
    }
}

godot::String IdeamEditorGizmoAdapter::_get_handle_name(
        const godot::Ref<godot::EditorNode3DGizmo> &p_gizmo,
        int32_t p_handle_id,
        bool p_secondary) const {
    if (!gizmo_.is_valid()) {
        return "Handle";
    }
    return gizmo_->get_handle_name(p_gizmo->get_node_3d(), p_handle_id, p_secondary);
}

godot::Variant IdeamEditorGizmoAdapter::_get_handle_value(
        const godot::Ref<godot::EditorNode3DGizmo> &p_gizmo,
        int32_t p_handle_id,
        bool p_secondary) const {
    if (!gizmo_.is_valid()) {
        return godot::Variant();
    }
    return gizmo_->get_handle_value(p_gizmo->get_node_3d(), p_handle_id, p_secondary);
}

void IdeamEditorGizmoAdapter::_set_handle(
        const godot::Ref<godot::EditorNode3DGizmo> &p_gizmo,
        int32_t p_handle_id,
        bool p_secondary,
        godot::Camera3D *p_camera,
        const godot::Vector2 &p_screen_pos) {
    (void)p_secondary;
    if (!gizmo_.is_valid() || !p_camera) {
        return;
    }
    auto *node = p_gizmo->get_node_3d();
    if (!node) {
        return;
    }

    const GizmoRay ray = make_ray_from_camera(p_camera, p_screen_pos);
    if (!drag_active_ || active_handle_id_ != p_handle_id) {
        drag_active_      = true;
        active_handle_id_ = p_handle_id;
        gizmo_->on_handle_drag_begin(node, p_handle_id, ray);
    }
    gizmo_->on_handle_drag_update(node, p_handle_id, ray, last_modifiers_);
}

void IdeamEditorGizmoAdapter::_commit_handle(
        const godot::Ref<godot::EditorNode3DGizmo> &p_gizmo,
        int32_t p_handle_id,
        bool p_secondary,
        const godot::Variant &p_restore,
        bool p_cancel) {
    (void)p_secondary;
    (void)p_restore;
    drag_active_      = false;
    active_handle_id_ = -1;
    if (!gizmo_.is_valid()) {
        return;
    }
    auto *node = p_gizmo->get_node_3d();
    if (!node) {
        return;
    }
    gizmo_->on_handle_drag_commit(node, p_handle_id, p_cancel);
    node->update_gizmos();
}

#endif // TOOLS_ENABLED

// ============================================================================
// IdeamViewportGizmoBackend (Contexts 2, 3, and 4 — Runtime-Safe Renderer)
// ============================================================================

void IdeamViewportGizmoBackend::_bind_methods() {
    using namespace godot;

    ADD_SIGNAL(MethodInfo("redraw_requested"));

    ClassDB::bind_method(D_METHOD("set_style_resolver", "resolver"), &IdeamViewportGizmoBackend::set_style_resolver);
    ClassDB::bind_method(D_METHOD("get_style_resolver"), &IdeamViewportGizmoBackend::get_style_resolver);
    ClassDB::bind_method(D_METHOD("request_redraw"), &IdeamViewportGizmoBackend::request_redraw);
}

IdeamViewportGizmoBackend::~IdeamViewportGizmoBackend() {
    _clear_rendered_instances();
}

void IdeamViewportGizmoBackend::_ensure_style_resolver() {
    if (style_resolver_.is_null()) {
        style_resolver_.instantiate();
    }
}

void IdeamViewportGizmoBackend::_notification(int p_what) {
    if (p_what == NOTIFICATION_EXIT_WORLD || p_what == NOTIFICATION_EXIT_TREE) {
        _clear_rendered_instances();
    } else if (p_what == NOTIFICATION_VISIBILITY_CHANGED) {
        _sync_instance_visibility();
    }
}

void IdeamViewportGizmoBackend::set_style_resolver(const godot::Ref<IdeamGizmoStyleResolver> &p_resolver) {
    style_resolver_ = p_resolver;
    _ensure_style_resolver();
}

godot::Ref<IdeamGizmoStyleResolver> IdeamViewportGizmoBackend::get_style_resolver() {
    _ensure_style_resolver();
    return style_resolver_;
}

void IdeamViewportGizmoBackend::set_depth_test_override(bool p_enabled, GizmoDepthTestMode p_mode) {
    use_depth_test_override_ = p_enabled;
    depth_test_override_     = p_mode;
}

void IdeamViewportGizmoBackend::_clear_rendered_instances() {
    if (auto *rs = godot::RenderingServer::get_singleton()) {
        for (auto &inst : rendered_instances_) {
            if (inst.instance_rid.is_valid()) {
                rs->free_rid(inst.instance_rid);
            }
        }
    }
    rendered_instances_.clear();
    pickable_handles_.clear();
}

void IdeamViewportGizmoBackend::_sync_instance_visibility() {
    auto *rs = godot::RenderingServer::get_singleton();
    if (!rs) {
        return;
    }
    const bool visible = is_inside_tree() && is_visible_in_tree();
    for (const auto &inst : rendered_instances_) {
        if (inst.instance_rid.is_valid()) {
            rs->instance_set_visible(inst.instance_rid, visible);
        }
    }
}

void IdeamViewportGizmoBackend::begin_frame() {
    _clear_rendered_instances();
}

void IdeamViewportGizmoBackend::append_draw_list(
        int32_t p_gizmo_index,
        const godot::Transform3D &p_target_xform,
        const IdeamGizmoDrawList &p_list) {
    if (!is_inside_tree() || !get_world_3d().is_valid()) {
        return;
    }
    _submit_draw_list(p_gizmo_index, p_target_xform, p_list);
}

void IdeamViewportGizmoBackend::_submit_draw_list(
        int32_t p_gizmo_index,
        const godot::Transform3D &p_target_xform,
        const IdeamGizmoDrawList &p_list) {
    auto *rs = godot::RenderingServer::get_singleton();
    if (!rs) {
        return;
    }
    const godot::RID scenario = get_world_3d()->get_scenario();
    if (!scenario.is_valid()) {
        return;
    }
    _ensure_style_resolver();

    auto add_rs_mesh = [&](const godot::Ref<godot::Mesh> &p_mesh,
                           const godot::Ref<godot::Material> &p_mat,
                           const godot::Transform3D &p_xform) {
        if (p_mesh.is_null()) {
            return;
        }
        const godot::RID rid = rs->instance_create();
        rs->instance_set_base(rid, p_mesh->get_rid());
        rs->instance_set_scenario(rid, scenario);
        rs->instance_set_transform(rid, p_xform);
        rs->instance_set_visible(rid, is_visible_in_tree());
        if (p_mat.is_valid()) {
            rs->instance_geometry_set_material_override(rid, p_mat->get_rid());
        }
        rendered_instances_.push_back({rid, p_mesh, p_mat});
    };

    // 1. Line batches via ImmediateMesh
    for (const auto &batch : p_list.line_batches()) {
        if (batch.points.size() < 2) {
            continue;
        }
        const GizmoDepthTestMode depth_mode = use_depth_test_override_ ? depth_test_override_ : batch.depth_test;
        const ResolvedGizmoStyle style      = style_resolver_->resolve_style(
                batch.role, batch.state_flags, HANDLE_SHAPE_SPHERE, depth_mode);

        godot::Ref<godot::ImmediateMesh> imm;
        imm.instantiate();
        imm->surface_begin(godot::Mesh::PRIMITIVE_LINES, style.material);
        for (int64_t i = 0; i < batch.points.size(); ++i) {
            imm->surface_add_vertex(batch.points[i]);
        }
        imm->surface_end();
        add_rs_mesh(imm, style.material, p_target_xform);
    }

    // 2. Explicit mesh commands
    for (const auto &mcmd : p_list.meshes()) {
        if (mcmd.mesh.is_null()) {
            continue;
        }
        const GizmoDepthTestMode depth_mode = use_depth_test_override_ ? depth_test_override_ : mcmd.depth_test;
        const ResolvedGizmoStyle style      = style_resolver_->resolve_style(
                mcmd.role, mcmd.state_flags, HANDLE_SHAPE_SPHERE, depth_mode);
        add_rs_mesh(mcmd.mesh, style.material, p_target_xform * mcmd.transform);
    }

    // 3. Interactive handles (rendered with shape mesh or Theme3DResource diegetic mesh + recorded for picking)
    for (const auto &h : p_list.handles()) {
        const GizmoDepthTestMode depth_mode = use_depth_test_override_ ? depth_test_override_ : h.depth_test;
        const ResolvedGizmoStyle style      = style_resolver_->resolve_style(
                h.role, h.state_flags, h.shape, depth_mode);
        const godot::Vector3 world_pos = p_target_xform.xform(h.position);
        const real_t effective_r       = h.radius * style.handle_scale;

        const godot::Transform3D hxform(
                godot::Basis::from_scale(godot::Vector3(effective_r, effective_r, effective_r)),
                world_pos);
        add_rs_mesh(style.handle_mesh, style.material, hxform);

        PickableHandle ph{};
        ph.gizmo_index  = p_gizmo_index;
        ph.handle_id    = h.id;
        ph.world_pos    = world_pos;
        ph.world_radius = effective_r;
        ph.secondary    = h.secondary;
        pickable_handles_.push_back(ph);
    }
}

bool IdeamViewportGizmoBackend::pick_handle(
        const GizmoRay &p_ray,
        int32_t &r_gizmo_index,
        int32_t &r_handle_id,
        real_t p_pick_radius_scale) const {
    if (!p_ray.is_valid() || pickable_handles_.empty()) {
        return false;
    }

    const godot::Vector3 rd = p_ray.normal.normalized();
    real_t best_t           = std::numeric_limits<real_t>::max();
    bool found              = false;

    for (const auto &ph : pickable_handles_) {
        const godot::Vector3 oc = ph.world_pos - p_ray.origin;
        const real_t proj       = oc.dot(rd);
        if (proj < static_cast<real_t>(0.0)) {
            continue;
        }
        const godot::Vector3 closest = p_ray.origin + rd * proj;
        const real_t dist_sq         = (ph.world_pos - closest).length_squared();
        const real_t r               = ph.world_radius * std::max(static_cast<real_t>(1.0), p_pick_radius_scale);
        if (dist_sq <= r * r && proj < best_t) {
            best_t        = proj;
            r_gizmo_index = ph.gizmo_index;
            r_handle_id   = ph.handle_id;
            found         = true;
        }
    }
    return found;
}

void IdeamViewportGizmoBackend::request_redraw() {
    emit_signal("redraw_requested");
}

// ============================================================================
// IdeamGizmoSession (Contexts 2, 3, and 4 Orchestrator)
// ============================================================================

void IdeamGizmoSession::_bind_methods() {
    using namespace godot;

    ADD_SIGNAL(MethodInfo("handle_drag_started", PropertyInfo(Variant::INT, "handle_id")));
    ADD_SIGNAL(MethodInfo(
            "handle_drag_committed",
            PropertyInfo(Variant::INT, "handle_id"),
            PropertyInfo(Variant::BOOL, "cancelled")));
    ADD_SIGNAL(MethodInfo(
            "gizmo_handle_committed",
            PropertyInfo(Variant::STRING, "gizmo_name"),
            PropertyInfo(Variant::INT, "handle_id"),
            PropertyInfo(Variant::BOOL, "cancelled")));

    ClassDB::bind_method(D_METHOD("set_tool_context", "context"), &IdeamGizmoSession::set_tool_context);
    ClassDB::bind_method(D_METHOD("get_tool_context"), &IdeamGizmoSession::get_tool_context);

    ClassDB::bind_method(D_METHOD("set_target_node", "target"), &IdeamGizmoSession::set_target_node);
    ClassDB::bind_method(D_METHOD("get_target_node"), &IdeamGizmoSession::get_target_node);

    ClassDB::bind_method(D_METHOD("set_camera", "camera"), &IdeamGizmoSession::set_camera);
    ClassDB::bind_method(D_METHOD("get_camera"), &IdeamGizmoSession::get_camera);

    ClassDB::bind_method(D_METHOD("set_active_tool_mode", "mode"), &IdeamGizmoSession::set_active_tool_mode);
    ClassDB::bind_method(D_METHOD("get_active_tool_mode"), &IdeamGizmoSession::get_active_tool_mode);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "active_tool_mode"), "set_active_tool_mode", "get_active_tool_mode");

    ClassDB::bind_method(D_METHOD("set_diegetic_depth_test", "enabled"), &IdeamGizmoSession::set_diegetic_depth_test);
    ClassDB::bind_method(
            D_METHOD("is_diegetic_depth_test_enabled"),
            &IdeamGizmoSession::is_diegetic_depth_test_enabled);
    ADD_PROPERTY(
            PropertyInfo(Variant::BOOL, "diegetic_depth_test"),
            "set_diegetic_depth_test",
            "is_diegetic_depth_test_enabled");

    ClassDB::bind_method(D_METHOD("get_style_resolver"), &IdeamGizmoSession::get_style_resolver);
    ClassDB::bind_method(D_METHOD("get_backend"), &IdeamGizmoSession::get_backend);

    ClassDB::bind_method(D_METHOD("add_gizmo", "gizmo"), &IdeamGizmoSession::add_gizmo);
    ClassDB::bind_method(D_METHOD("remove_gizmo", "gizmo"), &IdeamGizmoSession::remove_gizmo);
    ClassDB::bind_method(D_METHOD("clear_gizmos"), &IdeamGizmoSession::clear_gizmos);

    ClassDB::bind_method(D_METHOD("request_redraw"), &IdeamGizmoSession::request_redraw);
    ClassDB::bind_method(D_METHOD("mark_dirty"), &IdeamGizmoSession::mark_dirty);
    ClassDB::bind_method(D_METHOD("is_redraw_dirty"), &IdeamGizmoSession::is_redraw_dirty);
    ClassDB::bind_method(D_METHOD("rebuild_gizmos_now"), &IdeamGizmoSession::rebuild_gizmos_now);

    ClassDB::bind_method(D_METHOD("handle_input_event", "event"), &IdeamGizmoSession::handle_input_event);
    ClassDB::bind_method(
            D_METHOD(
                    "handle_spatial_ray",
                    "ray_origin",
                    "ray_dir",
                    "trigger_pressed",
                    "trigger_just_pressed",
                    "trigger_just_released"),
            &IdeamGizmoSession::handle_spatial_ray);

    ClassDB::bind_method(D_METHOD("_on_gizmo_redraw_requested"), &IdeamGizmoSession::_on_gizmo_redraw_requested);
    ClassDB::bind_method(D_METHOD("_on_theme_3d_changed", "theme_3d"), &IdeamGizmoSession::_on_theme_3d_changed);
}

IdeamGizmoSession::IdeamGizmoSession() {
    set_process(true);
}

IdeamGizmoSession::~IdeamGizmoSession() {
    if (tool_context_.is_valid()) {
        const godot::Callable theme_cb(this, "_on_theme_3d_changed");
        if (tool_context_->is_connected("theme_3d_changed", theme_cb)) {
            tool_context_->disconnect("theme_3d_changed", theme_cb);
        }
    }
    const godot::Callable redraw_cb(this, "_on_gizmo_redraw_requested");
    for (auto &g : gizmos_) {
        if (g.is_valid() && g->is_connected("redraw_requested", redraw_cb)) {
            g->disconnect("redraw_requested", redraw_cb);
        }
    }
    if (IdeamViewportGizmoBackend *live_backend = _resolve_backend()) {
        if (live_backend->is_connected("redraw_requested", redraw_cb)) {
            live_backend->disconnect("redraw_requested", redraw_cb);
        }
    }
    backend_    = nullptr;
    backend_id_ = 0u;
}

IdeamViewportGizmoBackend *IdeamGizmoSession::_resolve_backend() const {
    if (backend_id_ == 0u) {
        return nullptr;
    }
    return godot::Object::cast_to<IdeamViewportGizmoBackend>(
            godot::ObjectDB::get_instance(backend_id_));
}

void IdeamGizmoSession::_ensure_backend() {
    if (style_resolver_.is_null()) {
        style_resolver_.instantiate();
        if (tool_context_.is_valid()) {
            style_resolver_->set_tool_context(tool_context_);
        }
    }
    backend_ = _resolve_backend();
    if (!backend_) {
        backend_    = memnew(IdeamViewportGizmoBackend);
        backend_id_ = backend_->get_instance_id();
        backend_->set_name("IdeamViewportGizmoBackend");
        backend_->set_style_resolver(style_resolver_);
        backend_->set_depth_test_override(
                diegetic_depth_test_,
                diegetic_depth_test_ ? DEPTH_TEST_DIEGETIC_WORLD : DEPTH_TEST_OVERLAY);
        const godot::Callable cb(this, "_on_gizmo_redraw_requested");
        if (!backend_->is_connected("redraw_requested", cb)) {
            backend_->connect("redraw_requested", cb);
        }
        add_child(backend_);
    }
}

void IdeamGizmoSession::_notification(int p_what) {
    switch (p_what) {
        case NOTIFICATION_ENTER_TREE: {
            _ensure_backend();
            has_last_target_xform_ = false;
            request_redraw();
            break;
        }
        case NOTIFICATION_VISIBILITY_CHANGED: {
            request_redraw();
            break;
        }
        case NOTIFICATION_EXIT_TREE: {
            if (is_dragging_) {
                _commit_drag(_resolve_target(), true, false);
            }
            hovered_gizmo_         = -1;
            hovered_handle_        = -1;
            has_last_target_xform_ = false;
            redraw_dirty_          = false;
            if (IdeamViewportGizmoBackend *live_backend = _resolve_backend()) {
                live_backend->begin_frame();
            }
            break;
        }
        case NOTIFICATION_PREDELETE: {
            const godot::Callable redraw_cb(this, "_on_gizmo_redraw_requested");
            if (IdeamViewportGizmoBackend *live_backend = _resolve_backend()) {
                if (live_backend->is_connected("redraw_requested", redraw_cb)) {
                    live_backend->disconnect("redraw_requested", redraw_cb);
                }
            }
            backend_    = nullptr;
            backend_id_ = 0u;
            break;
        }
        case NOTIFICATION_PROCESS: {
            if (!redraw_dirty_) {
                if (godot::Node3D *target = _resolve_target(); target && target->is_inside_tree()) {
                    const godot::Transform3D current_xform = target->get_global_transform();
                    if (!has_last_target_xform_ || !current_xform.is_equal_approx(last_target_xform_)) {
                        request_redraw();
                    }
                } else if (has_last_target_xform_) {
                    request_redraw();
                }
            }
            if (redraw_dirty_) {
                rebuild_gizmos_now();
            }
            break;
        }
        default:
            break;
    }
}

godot::Node3D *IdeamGizmoSession::_resolve_target() const {
    if (target_node_id_ == 0u) {
        return nullptr;
    }
    return godot::Object::cast_to<godot::Node3D>(godot::ObjectDB::get_instance(target_node_id_));
}

godot::Camera3D *IdeamGizmoSession::_resolve_camera() const {
    if (camera_node_id_ != 0u) {
        if (auto *cam = godot::Object::cast_to<godot::Camera3D>(godot::ObjectDB::get_instance(camera_node_id_))) {
            return cam;
        }
    }
    if (is_inside_tree() && get_viewport()) {
        return get_viewport()->get_camera_3d();
    }
    return nullptr;
}

void IdeamGizmoSession::_on_gizmo_redraw_requested() {
    request_redraw();
}

void IdeamGizmoSession::_on_theme_3d_changed(const godot::Ref<Theme3DResource> &p_theme_3d) {
    (void)p_theme_3d;
    if (style_resolver_.is_valid()) {
        style_resolver_->clear_cache();
    }
    request_redraw();
}

void IdeamGizmoSession::set_tool_context(const godot::Ref<ToolContext> &p_context) {
    _ensure_backend();
    const godot::Callable cb(this, "_on_theme_3d_changed");
    if (tool_context_.is_valid() && tool_context_->is_connected("theme_3d_changed", cb)) {
        tool_context_->disconnect("theme_3d_changed", cb);
    }
    tool_context_ = p_context;
    if (tool_context_.is_valid() && !tool_context_->is_connected("theme_3d_changed", cb)) {
        tool_context_->connect("theme_3d_changed", cb);
    }
    if (style_resolver_.is_valid()) {
        style_resolver_->set_tool_context(tool_context_);
    }
    for (auto &g : gizmos_) {
        if (g.is_valid()) {
            g->set_tool_context(tool_context_);
        }
    }
    request_redraw();
}

void IdeamGizmoSession::set_target_node(godot::Node3D *p_target) {
    if (is_dragging_) {
        _commit_drag(_resolve_target(), true, false);
    }
    target_node_id_        = p_target ? p_target->get_instance_id() : 0u;
    is_dragging_           = false;
    drag_gizmo_            = -1;
    drag_handle_           = -1;
    hovered_gizmo_         = -1;
    hovered_handle_        = -1;
    has_last_target_xform_ = false;
    request_redraw();
}

void IdeamGizmoSession::set_camera(godot::Camera3D *p_camera) {
    camera_node_id_ = p_camera ? p_camera->get_instance_id() : 0u;
    request_redraw();
}

void IdeamGizmoSession::set_active_tool_mode(const godot::StringName &p_mode) {
    active_tool_mode_ = p_mode;
    for (auto &g : gizmos_) {
        if (g.is_valid()) {
            g->set_active_tool_mode(p_mode);
        }
    }
    request_redraw();
}

void IdeamGizmoSession::set_diegetic_depth_test(bool p_enabled) {
    diegetic_depth_test_ = p_enabled;
    _ensure_backend();
    if (IdeamViewportGizmoBackend *live_backend = _resolve_backend()) {
        live_backend->set_depth_test_override(p_enabled, p_enabled ? DEPTH_TEST_DIEGETIC_WORLD : DEPTH_TEST_OVERLAY);
    }
    request_redraw();
}

godot::Ref<IdeamGizmoStyleResolver> IdeamGizmoSession::get_style_resolver() {
    _ensure_backend();
    return style_resolver_;
}

IdeamViewportGizmoBackend *IdeamGizmoSession::get_backend() {
    _ensure_backend();
    return _resolve_backend();
}

void IdeamGizmoSession::add_gizmo(const godot::Ref<IdeamGizmo> &p_gizmo) {
    if (p_gizmo.is_null()) {
        return;
    }
    for (const auto &existing : gizmos_) {
        if (existing == p_gizmo) {
            return;
        }
    }
    if (tool_context_.is_valid()) {
        p_gizmo->set_tool_context(tool_context_);
    }
    p_gizmo->set_active_tool_mode(active_tool_mode_);
    const godot::Callable cb(this, "_on_gizmo_redraw_requested");
    if (!p_gizmo->is_connected("redraw_requested", cb)) {
        p_gizmo->connect("redraw_requested", cb);
    }
    gizmos_.push_back(p_gizmo);
    request_redraw();
}

void IdeamGizmoSession::remove_gizmo(const godot::Ref<IdeamGizmo> &p_gizmo) {
    if (p_gizmo.is_null()) {
        return;
    }
    const godot::Callable cb(this, "_on_gizmo_redraw_requested");
    if (p_gizmo->is_connected("redraw_requested", cb)) {
        p_gizmo->disconnect("redraw_requested", cb);
    }
    std::erase_if(gizmos_, [&](const godot::Ref<IdeamGizmo> &g) { return g == p_gizmo; });
    request_redraw();
}

void IdeamGizmoSession::clear_gizmos() {
    if (is_dragging_) {
        _commit_drag(_resolve_target(), true, false);
    }
    const godot::Callable cb(this, "_on_gizmo_redraw_requested");
    for (auto &g : gizmos_) {
        if (g.is_valid() && g->is_connected("redraw_requested", cb)) {
            g->disconnect("redraw_requested", cb);
        }
    }
    gizmos_.clear();
    hovered_gizmo_         = -1;
    hovered_handle_        = -1;
    has_last_target_xform_ = false;
    if (IdeamViewportGizmoBackend *live_backend = _resolve_backend()) {
        live_backend->begin_frame();
    }
    redraw_dirty_ = false;
}

void IdeamGizmoSession::request_redraw() {
    redraw_dirty_ = true;
}

void IdeamGizmoSession::rebuild_gizmos_now() {
    _ensure_backend();
    redraw_dirty_ = false;
    IdeamViewportGizmoBackend *live_backend = _resolve_backend();
    if (!live_backend) {
        return;
    }
    live_backend->begin_frame();

    if (!is_inside_tree() || !is_visible_in_tree()) {
        has_last_target_xform_ = false;
        return;
    }

    godot::Node3D *target = _resolve_target();
    if (!target || !target->is_inside_tree()) {
        has_last_target_xform_ = false;
        return;
    }

    godot::Camera3D *cam = _resolve_camera();
    GizmoViewState view{};
    view.camera            = cam;
    view.is_editor_context = false;
    view.modifiers         = modifiers_;
    view.active_tool_mode  = active_tool_mode_;
    if (cam) {
        view.camera_position = cam->get_global_position();
        view.camera_forward  = -cam->get_global_transform().basis.get_column(2);
    }
    if (get_viewport()) {
        view.viewport_size = get_viewport()->get_visible_rect().size;
    }

    const godot::Transform3D target_xform = target->get_global_transform();
    last_target_xform_                    = target_xform;
    has_last_target_xform_                = true;

    for (int32_t i = 0; i < static_cast<int32_t>(gizmos_.size()); ++i) {
        const auto &g = gizmos_[static_cast<size_t>(i)];
        if (g.is_null() || !g->is_enabled() || !g->can_handle(target)) {
            continue;
        }
        view.hovered_handle_id = (hovered_gizmo_ == i) ? hovered_handle_ : -1;
        view.active_handle_id  = (is_dragging_ && drag_gizmo_ == i) ? drag_handle_ : -1;

        IdeamGizmoDrawList draw_list;
        g->build_draw_list(target, draw_list, view);
        live_backend->append_draw_list(i, target_xform, draw_list);
    }
}

bool IdeamGizmoSession::_begin_drag(
        godot::Node3D *p_target,
        int32_t p_gizmo_idx,
        int32_t p_handle_id,
        const GizmoRay &p_ray,
        bool p_has_screen_pos,
        const godot::Vector2 &p_screen_pos) {
    if (!p_target || p_gizmo_idx < 0 || p_gizmo_idx >= static_cast<int32_t>(gizmos_.size())) {
        return false;
    }
    const auto &gizmo = gizmos_[static_cast<size_t>(p_gizmo_idx)];
    if (gizmo.is_null()) {
        return false;
    }
    is_dragging_      = true;
    drag_gizmo_       = p_gizmo_idx;
    drag_handle_      = p_handle_id;
    press_screen_pos_ = p_has_screen_pos ? p_screen_pos : godot::Vector2();
    drag_moved_       = false;
    gizmo->on_handle_drag_begin(p_target, p_handle_id, p_ray);
    request_redraw();
    emit_signal("handle_drag_started", p_handle_id);
    return true;
}

bool IdeamGizmoSession::_update_drag(godot::Node3D *p_target, const GizmoRay &p_ray) {
    if (!is_dragging_ || !p_target) {
        return false;
    }
    if (drag_gizmo_ >= 0 && drag_gizmo_ < static_cast<int32_t>(gizmos_.size())) {
        const auto &gizmo = gizmos_[static_cast<size_t>(drag_gizmo_)];
        if (gizmo.is_valid()) {
            gizmo->on_handle_drag_update(p_target, drag_handle_, p_ray, modifiers_);
            request_redraw();
        }
    }
    return true;
}

bool IdeamGizmoSession::_commit_drag(godot::Node3D *p_target, bool p_cancel, bool p_allow_click) {
    if (!is_dragging_) {
        return false;
    }
    const int32_t g_idx  = drag_gizmo_;
    const int32_t h_id   = drag_handle_;
    const bool was_click = p_allow_click && !drag_moved_;

    is_dragging_ = false;
    drag_gizmo_  = -1;
    drag_handle_ = -1;
    drag_moved_  = false;

    bool click_consumed = false;
    godot::String gname;
    if (p_target && g_idx >= 0 && g_idx < static_cast<int32_t>(gizmos_.size())) {
        const auto &gizmo = gizmos_[static_cast<size_t>(g_idx)];
        if (gizmo.is_valid()) {
            gname = gizmo->get_gizmo_name();
            if (!p_cancel && was_click) {
                click_consumed = gizmo->on_handle_clicked(p_target, h_id, modifiers_);
            }
            const bool effective_cancel = p_cancel || click_consumed;
            gizmo->on_handle_drag_commit(p_target, h_id, effective_cancel);
        }
    }

    const bool final_cancelled = p_cancel || click_consumed;
    request_redraw();
    if (!gname.is_empty()) {
        emit_signal("gizmo_handle_committed", gname, h_id, final_cancelled);
    }
    emit_signal("handle_drag_committed", h_id, final_cancelled);
    return true;
}

bool IdeamGizmoSession::_update_hover(const GizmoRay &p_ray, real_t p_pick_radius_scale) {
    IdeamViewportGizmoBackend *live_backend = _resolve_backend();
    if (!live_backend) {
        return false;
    }
    int32_t hit_gizmo  = -1;
    int32_t hit_handle = -1;
    const bool hit     = live_backend->pick_handle(p_ray, hit_gizmo, hit_handle, p_pick_radius_scale);
    const int32_t next_g = hit ? hit_gizmo : -1;
    const int32_t next_h = hit ? hit_handle : -1;
    if (next_g != hovered_gizmo_ || next_h != hovered_handle_) {
        hovered_gizmo_  = next_g;
        hovered_handle_ = next_h;
        request_redraw();
    }
    return hit;
}

bool IdeamGizmoSession::handle_input_event(const godot::Ref<godot::InputEvent> &p_event) {
    if (p_event.is_null()) {
        return false;
    }
    _ensure_backend();
    godot::Node3D *target = _resolve_target();
    godot::Camera3D *cam  = _resolve_camera();

    // 1. Track modifier key transitions (e.g., Shift hold for focus mode) & Undo/Redo shortcuts
    const auto new_mods = extract_modifiers(p_event);
    if (new_mods != modifiers_) {
        modifiers_ = new_mods;
        if (target) {
            for (auto &g : gizmos_) {
                if (g.is_valid() && g->is_enabled() && g->can_handle(target)) {
                    if (g->on_modifier_state_changed(target, modifiers_)) {
                        request_redraw();
                    }
                }
            }
        }
    }

    if (auto *key_ev = godot::Object::cast_to<godot::InputEventKey>(p_event.ptr())) {
        if (key_ev->is_pressed() && !key_ev->is_echo()) {
            if (is_dragging_ && key_ev->get_keycode() == godot::KEY_ESCAPE) {
                return _commit_drag(target, true, false);
            }
            // Runtime Ctrl+Z / Ctrl+Y undo-redo dispatch
            if (key_ev->is_command_or_control_pressed() &&
                tool_context_.is_valid() &&
                tool_context_->get_undo_redo().is_valid()) {
                auto ur = tool_context_->get_undo_redo();
                if (!ur->is_using_editor_undo_redo()) {
                    if (key_ev->get_keycode() == godot::KEY_Z) {
                        const bool handled = key_ev->is_shift_pressed() ? ur->redo() : ur->undo();
                        if (handled) {
                            request_redraw();
                        }
                        return handled;
                    }
                    if (key_ev->get_keycode() == godot::KEY_Y) {
                        const bool handled = ur->redo();
                        if (handled) {
                            request_redraw();
                        }
                        return handled;
                    }
                }
            }
        }
        return false;
    }

    IdeamViewportGizmoBackend *live_backend = _resolve_backend();
    if (!target || !cam || !live_backend) {
        return false;
    }

    // 2. Mouse button press / release
    if (auto *mb = godot::Object::cast_to<godot::InputEventMouseButton>(p_event.ptr())) {
        if (mb->get_button_index() == godot::MOUSE_BUTTON_LEFT) {
            const GizmoRay ray = make_ray_from_camera(cam, mb->get_position());
            if (mb->is_pressed()) {
                int32_t hit_gizmo  = -1;
                int32_t hit_handle = -1;
                if (live_backend->pick_handle(ray, hit_gizmo, hit_handle)) {
                    return _begin_drag(target, hit_gizmo, hit_handle, ray, true, mb->get_position());
                }
            } else if (is_dragging_) {
                return _commit_drag(target, false, true);
            }
        }
        return false;
    }

    // 3. Mouse motion (drag update or hover highlight)
    if (auto *mm = godot::Object::cast_to<godot::InputEventMouseMotion>(p_event.ptr())) {
        const GizmoRay ray = make_ray_from_camera(cam, mm->get_position());
        if (is_dragging_) {
            if ((mm->get_position() - press_screen_pos_).length_squared() > static_cast<real_t>(9.0)) {
                drag_moved_ = true;
            }
            return _update_drag(target, ray);
        }
        _update_hover(ray, static_cast<real_t>(1.65));
    }

    return false;
}

bool IdeamGizmoSession::handle_spatial_ray(
        const godot::Vector3 &p_ray_origin,
        const godot::Vector3 &p_ray_dir,
        bool p_trigger_pressed,
        bool p_trigger_just_pressed,
        bool p_trigger_just_released) {
    _ensure_backend();
    godot::Node3D *target = _resolve_target();
    IdeamViewportGizmoBackend *live_backend = _resolve_backend();
    if (!target || !live_backend) {
        return false;
    }

    const GizmoRay ray{p_ray_origin, p_ray_dir.normalized()};

    if (p_trigger_just_pressed) {
        int32_t hit_gizmo  = -1;
        int32_t hit_handle = -1;
        if (live_backend->pick_handle(ray, hit_gizmo, hit_handle, static_cast<real_t>(2.0))) {
            return _begin_drag(target, hit_gizmo, hit_handle, ray, false, godot::Vector2());
        }
        return false;
    }

    if (p_trigger_just_released && is_dragging_) {
        return _commit_drag(target, false, false);
    }

    if (is_dragging_ && p_trigger_pressed) {
        drag_moved_ = true;
        return _update_drag(target, ray);
    }

    return _update_hover(ray, static_cast<real_t>(2.0));
}

} // namespace ideam::godot_ext
