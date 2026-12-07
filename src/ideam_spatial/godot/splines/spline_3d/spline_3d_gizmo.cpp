#include "godot/splines/spline_3d/spline_3d_gizmo.h"


#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

void Spline3DGizmo::_bind_methods() {}

bool Spline3DGizmo::can_handle(godot::Node3D *p_target) const {
    return p_target != nullptr && godot::Object::cast_to<SplineNode3D>(p_target) != nullptr;
}

godot::String Spline3DGizmo::get_gizmo_name() const {
    return "SplineNode3D";
}

int32_t Spline3DGizmo::get_priority() const {
    return -1;
}

void Spline3DGizmo::build_draw_list(
    godot::Node3D *p_target,
    IdeamGizmoDrawList &r_out,
    const GizmoViewState &p_view
) const {
    (void)p_view;
    auto *node = godot::Object::cast_to<SplineNode3D>(p_target);
    if (!node) return;

    godot::Ref<Spline3DResource> spline = node->get_spline();
    if (spline.is_null() || spline->get_point_count() <= 0) {
        return;
    }

    // 1..4. Curve, handles, tangents, splits, Bishop frames, and AABB cage via SplineHandleKit
    SplineHandleEmitOptions opts{};
    opts.handle_id_base         = HANDLE_ANCHOR_BASE;
    opts.subdivisions           = node->get_gizmo_subdivisions();
    opts.selected_section_index = node->get_selected_gizmo_section_index();
    opts.up_vector              = node->get_up_vector();
    opts.apply_tool_mode(get_active_tool_mode(), node->get_show_gizmo_frames());

    SplineHandleKit::emit_draw_list(spline, r_out, opts);

    // 5. Current Playback Pose Diamond (SplineNode3D-specific overlay)
    if (spline->get_section_count() > 0) {
        const godot::Transform3D play_xf = node->get_current_transform_on_spline();
        constexpr float R = 0.16f;
        const godot::Vector3 o = play_xf.origin;
        const godot::Vector3 x = play_xf.basis.get_column(0).normalized() * R;
        const godot::Vector3 y = play_xf.basis.get_column(1).normalized() * R;
        const godot::Vector3 z = -play_xf.basis.get_column(2).normalized() * (R * 1.6f);

        godot::PackedVector3Array play_lines;
        play_lines.push_back(o + x); play_lines.push_back(o + y);
        play_lines.push_back(o + y); play_lines.push_back(o - x);
        play_lines.push_back(o - x); play_lines.push_back(o - y);
        play_lines.push_back(o - y); play_lines.push_back(o + x);
        play_lines.push_back(o + x); play_lines.push_back(o + z);
        play_lines.push_back(o - x); play_lines.push_back(o + z);
        play_lines.push_back(o + y); play_lines.push_back(o + z);
        play_lines.push_back(o - y); play_lines.push_back(o + z);
        r_out.add_lines(play_lines, GIZMO_SNAP_PREVIEW);
    }
}

godot::String Spline3DGizmo::get_handle_name(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_target;
    (void)p_secondary;
    return SplineHandleKit::get_handle_name(p_handle_id, HANDLE_ANCHOR_BASE);
}

godot::Variant Spline3DGizmo::get_handle_value(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_secondary;
    auto *node = godot::Object::cast_to<SplineNode3D>(p_target);
    if (!node) return godot::Variant();
    return SplineHandleKit::get_handle_value(node->get_spline(), p_handle_id, HANDLE_ANCHOR_BASE);
}

void Spline3DGizmo::on_handle_drag_begin(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray
) {
    (void)p_ray;
    auto *node = godot::Object::cast_to<SplineNode3D>(p_target);
    if (!node || node->get_spline().is_null()) return;

    SplineHandleDragState st{};
    if (SplineHandleKit::begin_drag(node->get_spline(), p_handle_id, st, HANDLE_ANCHOR_BASE)) {
        active_drags_[node->get_instance_id()] = st;
    }
}

void Spline3DGizmo::on_handle_drag_update(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray,
    godot::BitField<godot::KeyModifierMask> p_modifiers
) {
    auto *node = godot::Object::cast_to<SplineNode3D>(p_target);
    if (!node || node->get_spline().is_null() || !p_ray.is_valid()) return;

    const uint64_t nid = node->get_instance_id();
    if (!active_drags_.has(nid)) {
        on_handle_drag_begin(p_target, p_handle_id, p_ray);
    }
    if (!active_drags_.has(nid)) return;

    SplineHandleDragOptions opts{};
    opts.handle_id_base = HANDLE_ANCHOR_BASE;
    opts.modifiers      = p_modifiers;

    const SplineHandleUpdateResult res = SplineHandleKit::update_drag(
        node,
        node->get_spline(),
        p_handle_id,
        p_ray,
        active_drags_[nid],
        opts
    );

    if (res.selected_point >= 0) {
        node->set_selected_gizmo_point_index(res.selected_point);
    }
    if (res.selected_section >= 0) {
        node->set_selected_gizmo_section_index(res.selected_section);
    }
    if (res.mutated) {
        node->update_gizmos();
    }
}

void Spline3DGizmo::on_handle_drag_commit(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_cancel
) {
    auto *node = godot::Object::cast_to<SplineNode3D>(p_target);
    if (!node || node->get_spline().is_null()) return;

    const uint64_t nid = node->get_instance_id();
    SplineHandleDragState st{};
    if (active_drags_.has(nid)) {
        st = active_drags_[nid];
        active_drags_.erase(nid);
    }

    godot::Ref<IdeamUndoRedo> ur = resolve_undo_redo();
    if (ur.is_null()) {
        ur = SplineHandleKit::resolve_fallback_undo_redo();
    }

    SplineHandleCommitOptions opts{};
    opts.handle_id_base      = HANDLE_ANCHOR_BASE;
    opts.action_prefix       = "Spline3D";
    opts.on_section_split_cb = [node](int32_t p_inserted_index) {
        node->set_selected_gizmo_point_index(p_inserted_index);
    };

    SplineHandleKit::commit_drag(node->get_spline(), p_handle_id, p_cancel, st, ur, opts);
    node->update_gizmos();
}

} // namespace ideam::godot_ext
