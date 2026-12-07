#include "godot/splines/spline_3d/spline_cage_gizmo.h"


namespace ideam::godot_ext {

void SplineCageGizmo::_bind_methods() {}

bool SplineCageGizmo::can_handle(godot::Node3D *p_target) const {
    return p_target != nullptr && godot::Object::cast_to<SplineCageNode3D>(p_target) != nullptr;
}

void SplineCageGizmo::build_draw_list(
    godot::Node3D *p_target,
    IdeamGizmoDrawList &r_out,
    const GizmoViewState &p_view
) const {
    (void)p_view;
    auto *node = godot::Object::cast_to<SplineCageNode3D>(p_target);
    if (!node || !node->get_show_cage_handles()) return;

    godot::Ref<SplineCageVolumeResource> cage = node->get_cage_volume();
    if (cage.is_null()) return;

    const int m_count     = cage->get_meridian_count();
    const int total_slots = cage->get_total_spline_count();
    const int subdivs     = node->get_gizmo_subdivisions();
    const godot::StringName mode = get_active_tool_mode();

    for (int slot = 0; slot < total_slots; ++slot) {
        godot::Ref<Spline3DResource> sp = cage->get_spline_at_slot(slot);
        if (sp.is_null() || sp->get_point_count() <= 0) continue;

        const bool is_meridian = (slot < m_count);
        const int family_idx   = is_meridian ? slot : (slot - m_count);

        SplineHandleEmitOptions opts{};
        opts.handle_id_base      = SplineHandleKit::make_slot_base(slot);
        opts.subdivisions        = subdivs;
        opts.emit_aabb_cage      = false; // Avoid cluttering multi-spline cages with per-spline AABB boxes
        opts.anchor_radius       = static_cast<real_t>(0.042);
        opts.tangent_radius      = static_cast<real_t>(0.030);
        opts.split_radius        = static_cast<real_t>(0.026);
        opts.curve_role_override = is_meridian ? GIZMO_HANDLE_SPLINE_ANCHOR : GIZMO_LINE_SEAM_HOLE;
        opts.anchor_role         = is_meridian ? GIZMO_HANDLE_SPLINE_ANCHOR : GIZMO_HANDLE_SCAFFOLD;
        opts.label_prefix        = (is_meridian ? godot::String("Meridian #") : godot::String("Latitude #")) +
                                   godot::String::num_int64(family_idx) + godot::String(" ");
        opts.apply_tool_mode(mode, false);
        opts.anchor_filter = [cage, slot](int32_t p_pt_idx) -> bool {
            return cage->is_canonical_slot_point(slot, p_pt_idx);
        };

        SplineHandleKit::emit_draw_list(sp, r_out, opts);
    }
}

godot::String SplineCageGizmo::get_handle_name(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_secondary;
    auto *node = godot::Object::cast_to<SplineCageNode3D>(p_target);
    if (!node || node->get_cage_volume().is_null()) return "Cage Handle";
    auto cage = node->get_cage_volume();

    const int32_t slot = SplineHandleKit::resolve_slot_index(p_handle_id);
    if (slot < 0 || slot >= cage->get_total_spline_count()) return "Cage Handle";

    const bool is_meridian = cage->is_slot_meridian(slot);
    const int family_idx   = is_meridian ? slot : (slot - cage->get_meridian_count());
    const godot::String prefix = (is_meridian ? godot::String("Meridian #") : godot::String("Latitude #")) +
                                 godot::String::num_int64(family_idx) + godot::String(" ");

    return SplineHandleKit::get_handle_name(p_handle_id, SplineHandleKit::make_slot_base(slot), prefix);
}

godot::Variant SplineCageGizmo::get_handle_value(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_secondary;
    auto *node = godot::Object::cast_to<SplineCageNode3D>(p_target);
    if (!node || node->get_cage_volume().is_null()) return godot::Variant();
    auto cage = node->get_cage_volume();

    const int32_t slot = SplineHandleKit::resolve_slot_index(p_handle_id);
    godot::Ref<Spline3DResource> sp = cage->get_spline_at_slot(slot);
    if (sp.is_null()) return godot::Variant();

    return SplineHandleKit::get_handle_value(sp, p_handle_id, SplineHandleKit::make_slot_base(slot));
}

void SplineCageGizmo::on_handle_drag_begin(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray
) {
    (void)p_ray;
    auto *node = godot::Object::cast_to<SplineCageNode3D>(p_target);
    if (!node || node->get_cage_volume().is_null()) return;
    auto cage = node->get_cage_volume();

    const int32_t slot = SplineHandleKit::resolve_slot_index(p_handle_id);
    godot::Ref<Spline3DResource> sp = cage->get_spline_at_slot(slot);
    if (sp.is_null()) return;

    CageDragState st{};
    st.slot_index            = slot;
    st.initial_cage_snapshot = cage->get_snapshot_state();
    st.active                = SplineHandleKit::begin_drag(sp, p_handle_id, st.spline_state, SplineHandleKit::make_slot_base(slot));
    if (st.active) {
        active_drags_[node->get_instance_id()] = st;
    }
}

void SplineCageGizmo::on_handle_drag_update(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray,
    godot::BitField<godot::KeyModifierMask> p_modifiers
) {
    auto *node = godot::Object::cast_to<SplineCageNode3D>(p_target);
    if (!node || node->get_cage_volume().is_null() || !p_ray.is_valid()) return;
    auto cage = node->get_cage_volume();

    const uint64_t nid = node->get_instance_id();
    if (!active_drags_.has(nid)) {
        on_handle_drag_begin(p_target, p_handle_id, p_ray);
    }
    if (!active_drags_.has(nid)) return;

    CageDragState &st = active_drags_[nid];
    godot::Ref<Spline3DResource> sp = cage->get_spline_at_slot(st.slot_index);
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

    const SplineHandleUpdateResult res = SplineHandleKit::update_drag(
        node,
        sp,
        p_handle_id,
        p_ray,
        st.spline_state,
        opts
    );
    if (res.mutated) {
        node->update_gizmos();
    }
}

void SplineCageGizmo::on_handle_drag_commit(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_cancel
) {
    auto *node = godot::Object::cast_to<SplineCageNode3D>(p_target);
    if (!node || node->get_cage_volume().is_null()) return;
    auto cage = node->get_cage_volume();

    const uint64_t nid = node->get_instance_id();
    CageDragState st{};
    const bool had_state = active_drags_.has(nid);
    if (had_state) {
        st = active_drags_[nid];
        active_drags_.erase(nid);
    }

    if (cage->get_undo_redo().is_null()) {
        godot::Ref<IdeamUndoRedo> ur = resolve_undo_redo();
        if (ur.is_null()) ur = SplineHandleKit::resolve_fallback_undo_redo();
        cage->set_undo_redo(ur);
    }

    const int32_t slot = had_state ? st.slot_index : SplineHandleKit::resolve_slot_index(p_handle_id);
    godot::Ref<Spline3DResource> sp = cage->get_spline_at_slot(slot);
    if (sp.is_valid()) {
        SplineHandleCommitOptions opts{};
        opts.handle_id_base        = SplineHandleKit::make_slot_base(slot);
        opts.commit_to_spline_undo = false; // Cage commits one atomic multi-spline snapshot below
        SplineHandleKit::commit_drag(sp, p_handle_id, p_cancel, st.spline_state, godot::Ref<IdeamUndoRedo>(), opts);
    }

    if (had_state) {
        if (p_cancel) {
            cage->apply_snapshot_state(st.initial_cage_snapshot);
        } else {
            cage->rebuild_junction_pins();
            cage->commit_snapshot_action(
                "Edit SplineCageVolume via Gizmo",
                st.initial_cage_snapshot,
                cage->get_snapshot_state()
            );
        }
    }
    node->update_gizmos();
}

} // namespace ideam::godot_ext
