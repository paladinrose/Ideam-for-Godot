#include "godot/splines/spline_3d/csg_spline_gizmo.h"


namespace ideam::godot_ext {

void CSGSplineGizmo::_bind_methods() {}

bool CSGSplineGizmo::can_handle(godot::Node3D *p_target) const {
    return p_target != nullptr && godot::Object::cast_to<CSGSplineNode3D>(p_target) != nullptr;
}

GizmoSemanticRole CSGSplineGizmo::_role_for_csg_op(CSGSplineOperation p_op) noexcept {
    switch (p_op) {
        case CSG_SPLINE_DIFFERENCE:
        case CSG_SPLINE_SMOOTH_DIFFERENCE:
            return GIZMO_LIMIT_REACHED;
        case CSG_SPLINE_INTERSECTION:
            return GIZMO_LINE_RULER;
        case CSG_SPLINE_XOR:
            return GIZMO_HANDLE_FEATURE_MAJOR;
        case CSG_SPLINE_UNION:
        case CSG_SPLINE_SMOOTH_UNION:
        default:
            return GIZMO_HANDLE_SPLINE_ANCHOR;
    }
}

void CSGSplineGizmo::_emit_child_previews(
    const CSGSplineNode3D *p_node,
    const godot::Transform3D &p_local_to_root,
    IdeamGizmoDrawList &r_out
) {
    if (!p_node) return;
    const int child_count = p_node->get_child_count();
    for (int i = 0; i < child_count; ++i) {
        auto *child = godot::Object::cast_to<CSGSplineNode3D>(p_node->get_child(i));
        if (!child || !child->get_csg_enabled()) continue;

        const godot::Transform3D child_xf = p_local_to_root * child->get_transform();
        const GizmoSemanticRole op_role   = _role_for_csg_op(child->get_csg_operation());

        if (auto cage = child->get_spline_cage_resource(); cage.is_valid()) {
            const int total = cage->get_total_spline_count();
            for (int slot = 0; slot < total; ++slot) {
                auto sp = cage->get_spline_at_slot(slot);
                if (sp.is_null() || sp->get_point_count() < 2) continue;
                SplineHandleEmitOptions opts{};
                opts.local_transform     = child_xf;
                opts.subdivisions        = 8;
                opts.emit_anchors        = false;
                opts.emit_tangents       = false;
                opts.emit_section_splits = false;
                opts.emit_aabb_cage      = false;
                opts.curve_role_override = op_role;
                SplineHandleKit::emit_draw_list(sp, r_out, opts);
            }
        } else if (auto sp = child->get_spline_3d_resource(); sp.is_valid() && sp->get_point_count() >= 2) {
            SplineHandleEmitOptions opts{};
            opts.local_transform     = child_xf;
            opts.subdivisions        = 8;
            opts.emit_anchors        = false;
            opts.emit_tangents       = false;
            opts.emit_section_splits = false;
            opts.emit_aabb_cage      = false;
            opts.curve_role_override = op_role;
            SplineHandleKit::emit_draw_list(sp, r_out, opts);
        }

        _emit_child_previews(child, child_xf, r_out);
    }
}

void CSGSplineGizmo::build_draw_list(
    godot::Node3D *p_target,
    IdeamGizmoDrawList &r_out,
    const GizmoViewState &p_view
) const {
    (void)p_view;
    auto *node = godot::Object::cast_to<CSGSplineNode3D>(p_target);
    if (!node || !node->get_draw_editor_preview()) return;

    const GizmoSemanticRole op_role = _role_for_csg_op(node->get_csg_operation());
    const godot::StringName mode    = get_active_tool_mode();

    // 1. Interactive handles for this node's primary operand via SplineHandleKit
    if (auto cage = node->get_spline_cage_resource(); cage.is_valid()) {
        const int m_count     = cage->get_meridian_count();
        const int total_slots = cage->get_total_spline_count();
        for (int slot = 0; slot < total_slots; ++slot) {
            auto sp = cage->get_spline_at_slot(slot);
            if (sp.is_null() || sp->get_point_count() <= 0) continue;
            const bool is_meridian = (slot < m_count);
            const int fam_idx      = is_meridian ? slot : (slot - m_count);

            SplineHandleEmitOptions opts{};
            opts.handle_id_base      = SplineHandleKit::make_slot_base(slot);
            opts.subdivisions        = 10;
            opts.emit_aabb_cage      = false;
            opts.anchor_radius       = static_cast<real_t>(0.040);
            opts.tangent_radius      = static_cast<real_t>(0.028);
            opts.split_radius        = static_cast<real_t>(0.024);
            opts.curve_role_override = is_meridian ? op_role : GIZMO_LINE_SEAM_HOLE;
            opts.anchor_role         = op_role;
            opts.label_prefix        = (is_meridian ? godot::String("CSG Meridian #") : godot::String("CSG Latitude #")) +
                                       godot::String::num_int64(fam_idx) + godot::String(" ");
            opts.apply_tool_mode(mode, false);
            opts.anchor_filter = [cage, slot](int32_t p_pt_idx) -> bool {
                return cage->is_canonical_slot_point(slot, p_pt_idx);
            };
            SplineHandleKit::emit_draw_list(sp, r_out, opts);
        }
    } else if (auto sp = node->get_spline_3d_resource(); sp.is_valid() && sp->get_point_count() > 0) {
        SplineHandleEmitOptions opts{};
        opts.handle_id_base      = 0;
        opts.subdivisions        = 12;
        opts.curve_role_override = op_role;
        opts.anchor_role         = op_role;
        opts.label_prefix        = "CSG Tube ";
        opts.apply_tool_mode(mode, false);
        SplineHandleKit::emit_draw_list(sp, r_out, opts);

        // Draw tube radius cross-section rings at start/mid/end
        if (sp->get_section_count() > 0) {
            const real_t r = node->get_tube_radius();
            const real_t ts[3] = {static_cast<real_t>(0.0), static_cast<real_t>(0.5), static_cast<real_t>(1.0)};
            for (real_t t : ts) {
                const godot::Vector3 pos  = sp->sample(t, false);
                const godot::Vector3 tang = sp->get_tangent(t, false);
                r_out.add_circle(pos, tang, r, 16, op_role);
            }
        }
    }

    // 2. Dimmed curve previews of child CSG operands
    _emit_child_previews(node, godot::Transform3D(), r_out);

    // 3. Evaluated root AABB + live boolean intersection seam curves
    if (node->is_csg_root()) {
        const godot::AABB box = node->get_evaluated_aabb();
        if (box.size.length_squared() > 1e-5f) {
            r_out.add_wire_box(box.get_center(), box.size * 0.5f, godot::Basis(), GIZMO_LINE_CLEARANCE);
        }
        if (node->get_show_intersection_seams() && node->get_leaf_count() >= 2) {
            const godot::PackedVector3Array seams = node->get_intersection_seam_segments();
            if (!seams.is_empty()) {
                r_out.add_lines(seams, GIZMO_LINE_SEAM_HOLE);
            }
        }
    }
}

godot::String CSGSplineGizmo::get_handle_name(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_secondary;
    auto *node = godot::Object::cast_to<CSGSplineNode3D>(p_target);
    if (!node) return "CSG Spline Handle";

    if (auto cage = node->get_spline_cage_resource(); cage.is_valid()) {
        const int32_t slot = SplineHandleKit::resolve_slot_index(p_handle_id);
        return SplineHandleKit::get_handle_name(p_handle_id, SplineHandleKit::make_slot_base(slot), "CSG Cage ");
    }
    return SplineHandleKit::get_handle_name(p_handle_id, 0, "CSG Tube ");
}

godot::Variant CSGSplineGizmo::get_handle_value(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_secondary;
    auto *node = godot::Object::cast_to<CSGSplineNode3D>(p_target);
    if (!node) return godot::Variant();

    if (auto cage = node->get_spline_cage_resource(); cage.is_valid()) {
        const int32_t slot = SplineHandleKit::resolve_slot_index(p_handle_id);
        return SplineHandleKit::get_handle_value(cage->get_spline_at_slot(slot), p_handle_id, SplineHandleKit::make_slot_base(slot));
    }
    return SplineHandleKit::get_handle_value(node->get_spline_3d_resource(), p_handle_id, 0);
}

void CSGSplineGizmo::on_handle_drag_begin(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray
) {
    (void)p_ray;
    auto *node = godot::Object::cast_to<CSGSplineNode3D>(p_target);
    if (!node) return;

    CSGDragState st{};
    if (auto cage = node->get_spline_cage_resource(); cage.is_valid()) {
        const int32_t slot = SplineHandleKit::resolve_slot_index(p_handle_id);
        auto sp = cage->get_spline_at_slot(slot);
        if (sp.is_null()) return;
        st.is_cage_operand       = true;
        st.slot_index            = slot;
        st.initial_cage_snapshot = cage->get_snapshot_state();
        st.active                = SplineHandleKit::begin_drag(sp, p_handle_id, st.spline_state, SplineHandleKit::make_slot_base(slot));
    } else if (auto sp = node->get_spline_3d_resource(); sp.is_valid()) {
        st.is_cage_operand = false;
        st.slot_index      = 0;
        st.active          = SplineHandleKit::begin_drag(sp, p_handle_id, st.spline_state, 0);
    }

    if (st.active) {
        active_drags_[node->get_instance_id()] = st;
    }
}

void CSGSplineGizmo::on_handle_drag_update(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray,
    godot::BitField<godot::KeyModifierMask> p_modifiers
) {
    auto *node = godot::Object::cast_to<CSGSplineNode3D>(p_target);
    if (!node || !p_ray.is_valid()) return;

    const uint64_t nid = node->get_instance_id();
    if (!active_drags_.has(nid)) {
        on_handle_drag_begin(p_target, p_handle_id, p_ray);
    }
    if (!active_drags_.has(nid)) return;

    CSGDragState &st = active_drags_[nid];
    if (st.is_cage_operand) {
        auto cage = node->get_spline_cage_resource();
        if (cage.is_null()) return;
        auto sp = cage->get_spline_at_slot(st.slot_index);
        if (sp.is_null()) return;

        SplineHandleDragOptions opts{};
        opts.handle_id_base = SplineHandleKit::make_slot_base(st.slot_index);
        opts.modifiers      = p_modifiers;
        opts.on_point_mutated_cb = [cage, slot = st.slot_index](
            SplineHandleKind p_kind,
            int32_t p_pt_idx,
            const godot::Vector3 &p_applied
        ) {
            if (p_kind == SplineHandleKind::ANCHOR) {
                cage->propagate_slot_point_edit(slot, p_pt_idx, p_applied, true);
            }
        };

        const auto res = SplineHandleKit::update_drag(node, sp, p_handle_id, p_ray, st.spline_state, opts);
        if (res.mutated) node->update_gizmos();
    } else if (auto sp = node->get_spline_3d_resource(); sp.is_valid()) {
        SplineHandleDragOptions opts{};
        opts.handle_id_base = 0;
        opts.modifiers      = p_modifiers;
        const auto res = SplineHandleKit::update_drag(node, sp, p_handle_id, p_ray, st.spline_state, opts);
        if (res.mutated) node->update_gizmos();
    }
}

void CSGSplineGizmo::on_handle_drag_commit(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_cancel
) {
    auto *node = godot::Object::cast_to<CSGSplineNode3D>(p_target);
    if (!node) return;

    const uint64_t nid = node->get_instance_id();
    CSGDragState st{};
    const bool had_state = active_drags_.has(nid);
    if (had_state) {
        st = active_drags_[nid];
        active_drags_.erase(nid);
    }

    godot::Ref<IdeamUndoRedo> ur = resolve_undo_redo();
    if (ur.is_null()) ur = SplineHandleKit::resolve_fallback_undo_redo();

    if (st.is_cage_operand) {
        auto cage = node->get_spline_cage_resource();
        if (cage.is_valid()) {
            if (auto sp = cage->get_spline_at_slot(st.slot_index); sp.is_valid()) {
                SplineHandleCommitOptions opts{};
                opts.handle_id_base        = SplineHandleKit::make_slot_base(st.slot_index);
                opts.commit_to_spline_undo = false;
                SplineHandleKit::commit_drag(sp, p_handle_id, p_cancel, st.spline_state, godot::Ref<IdeamUndoRedo>(), opts);
            }
            cage->set_undo_redo(ur);
            if (p_cancel) {
                cage->apply_snapshot_state(st.initial_cage_snapshot);
            } else {
                cage->rebuild_junction_pins();
                cage->commit_snapshot_action(
                    "Edit CSGSpline Cage via Gizmo",
                    st.initial_cage_snapshot,
                    cage->get_snapshot_state()
                );
            }
        }
    } else if (auto sp = node->get_spline_3d_resource(); sp.is_valid()) {
        SplineHandleCommitOptions opts{};
        opts.handle_id_base = 0;
        opts.action_prefix  = "CSGSpline Tube";
        SplineHandleKit::commit_drag(sp, p_handle_id, p_cancel, st.spline_state, ur, opts);
    }

    node->rebuild_csg();
}

} // namespace ideam::godot_ext
