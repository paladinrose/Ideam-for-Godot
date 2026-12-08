#include "godot/characters/character_scaffold_gizmo.h"

#include "godot/characters/characters_undo_helper.h"
#include "godot/characters/loomis_character_node_3d.h"

#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/plane.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

namespace {

const core::BodyPlanParameterBound *find_ruler_unit_bound(const core::BodyPlanCore &p_plan) {
    for (const auto &b : p_plan.parameter_bounds()) {
        if (b.category == core::BodyPlanParamCategory::PARAM_RULER_UNIT) {
            return &b;
        }
    }
    return nullptr;
}

} // namespace

CharacterScaffoldGizmo::CharacterScaffoldGizmo() {
    set_active_tool_mode(godot::StringName("scaffolding"));
}

bool CharacterScaffoldGizmo::can_handle(godot::Node3D *p_target) const {
    auto *ch = godot::Object::cast_to<LoomisCharacterNode3D>(p_target);
    if (!ch || ch->get_character_resource().is_null()) {
        return false;
    }
    const godot::StringName mode = get_active_tool_mode();
    return mode == godot::StringName() || mode == godot::StringName("scaffolding");
}

void CharacterScaffoldGizmo::build_draw_list(
    godot::Node3D *p_target,
    IdeamGizmoDrawList &r_out,
    const GizmoViewState &p_view
) const {
    auto *ch = godot::Object::cast_to<LoomisCharacterNode3D>(p_target);
    if (!ch || ch->get_character_resource().is_null()) return;

    auto inst = ch->get_character_resource();
    if (inst->get_body_plan().is_null()) return;

    const auto &plan = inst->get_body_plan()->get_core_plan();
    const auto eval  = inst->get_core_instance().evaluate_stack(plan, 3u);
    const auto &sc   = eval.evaluated_scaffold;
    const auto &nodes = sc.nodes();
    const uint64_t inst_id = ch->get_instance_id();

    const bool is_dragging_this = active_drags_.has(inst_id) && active_drags_[inst_id].active;
    const bool limit_hit        = is_dragging_this && active_drags_[inst_id].limit_reached;
    const bool symmetry_active  = !inst->get_details_enabled() && sc.is_bilateral_symmetry_enabled();

    // Determine mirrored partner highlight handle when symmetry lockstep is engaged
    int32_t mirrored_active_hid = -1;
    int32_t mirrored_hover_hid  = -1;
    if (symmetry_active) {
        if (p_view.active_handle_id >= HANDLE_SCAFFOLD_NODE_BASE && p_view.active_handle_id < HANDLE_CAGE_BASE) {
            const uint32_t nid = static_cast<uint32_t>(p_view.active_handle_id - HANDLE_SCAFFOLD_NODE_BASE);
            const uint32_t pid = sc.get_symmetry_partner_id(nid);
            if (pid != 0xFFFFFFFFu) {
                mirrored_active_hid = HANDLE_SCAFFOLD_NODE_BASE + static_cast<int32_t>(pid);
            }
        }
        if (p_view.hovered_handle_id >= HANDLE_SCAFFOLD_NODE_BASE && p_view.hovered_handle_id < HANDLE_CAGE_BASE) {
            const uint32_t nid = static_cast<uint32_t>(p_view.hovered_handle_id - HANDLE_SCAFFOLD_NODE_BASE);
            const uint32_t pid = sc.get_symmetry_partner_id(nid);
            if (pid != 0xFFFFFFFFu) {
                mirrored_hover_hid = HANDLE_SCAFFOLD_NODE_BASE + static_cast<int32_t>(pid);
            }
        }
    }

    // 1. Bone / Socket Hierarchy Links & Interactive Scaffold Handles
    if (!nodes.empty()) {
        godot::PackedVector3Array bone_lines;
        for (const auto &sn : nodes) {
            const godot::Vector3 wp(sn.world_transform[3][0], sn.world_transform[3][1], sn.world_transform[3][2]);
            const int32_t hid = HANDLE_SCAFFOLD_NODE_BASE + static_cast<int32_t>(sn.node_id);

            uint32_t hstate = GIZMO_STATE_NONE;
            if (p_view.active_handle_id == hid || mirrored_active_hid == hid) {
                hstate |= GIZMO_STATE_DRAGGING;
                if (limit_hit) hstate |= GIZMO_STATE_LIMIT_REACHED;
            } else if (p_view.hovered_handle_id == hid || mirrored_hover_hid == hid) {
                hstate |= GIZMO_STATE_HOVER;
            }

            godot::String label = godot::String::utf8(sn.name.c_str());
            if (symmetry_active && sn.symmetry_pair_id != 0xFFFFFFFFu) {
                label += " [Sym]";
            }

            r_out.add_handle(
                hid,
                wp,
                GIZMO_HANDLE_SCAFFOLD,
                HANDLE_SHAPE_SPHERE,
                static_cast<real_t>(0.036),
                hstate,
                label,
                false
            );

            if (sn.parent_id != 0xFFFFFFFFu && sn.parent_id < nodes.size()) {
                const auto &pn = nodes[sn.parent_id];
                const godot::Vector3 pp(pn.world_transform[3][0], pn.world_transform[3][1], pn.world_transform[3][2]);
                bone_lines.append(pp);
                bone_lines.append(wp);

                // Visualize SocketPod angular joint limit arc fan at each non-root joint
                if (sn.socket.joint_limit_upper > sn.socket.joint_limit_lower + 1.0f) {
                    const float lo_rad = sn.socket.joint_limit_lower * (3.14159265f / 180.0f);
                    const float hi_rad = sn.socket.joint_limit_upper * (3.14159265f / 180.0f);
                    constexpr float kArcR = 0.085f;
                    constexpr int kSegs   = 8;
                    godot::PackedVector3Array arc_pts;
                    arc_pts.append(wp);
                    for (int s_i = 0; s_i <= kSegs; ++s_i) {
                        const float ang = lo_rad + (hi_rad - lo_rad) * (static_cast<float>(s_i) / static_cast<float>(kSegs));
                        const float ca = std::cos(ang) * kArcR;
                        const float sa = std::sin(ang) * kArcR;
                        godot::Vector3 off;
                        if (sn.socket.joint_axis_index == 0u)      off = godot::Vector3(0.0f, ca, sa);
                        else if (sn.socket.joint_axis_index == 1u) off = godot::Vector3(ca, 0.0f, sa);
                        else                                       off = godot::Vector3(ca, sa, 0.0f);
                        arc_pts.append(wp + off);
                    }
                    arc_pts.append(wp);
                    r_out.add_polyline(arc_pts, false, GIZMO_LINE_CLEARANCE);
                }
            }
        }
        if (!bone_lines.is_empty()) {
            r_out.add_lines(bone_lines, GIZMO_LINE_BONE_LINK);
        }
    }

    // 2. Loomis Canonical-Unit Proportion Ruler Staff + Interactive Crown/Unit Handle
    const auto &rg = sc.get_ruler_graph();
    float max_h = rg.get_base_unit_meters();
    for (const auto &rn : rg.nodes()) {
        if (rn.is_landmark) max_h = std::max(max_h, rn.computed_value);
    }

    // Draw subtle bilateral symmetry midline indicator when symmetry lockstep is active (Details OFF)
    if (symmetry_active) {
        r_out.add_segment(
            godot::Vector3(0.0f, 0.0f, 0.0f),
            godot::Vector3(0.0f, max_h + 0.12f, 0.0f),
            GIZMO_LINE_CLEARANCE
        );
    }

    const float staff_x = -0.85f;
    godot::PackedVector3Array ruler_lines;
    ruler_lines.append(godot::Vector3(staff_x, 0.0f, 0.0f));
    ruler_lines.append(godot::Vector3(staff_x, max_h, 0.0f));

    const float unit = std::max(0.05f, rg.get_base_unit_meters());
    for (float y = 0.0f; y <= max_h + 1e-3f; y += unit) {
        ruler_lines.append(godot::Vector3(staff_x - 0.07f, y, 0.0f));
        ruler_lines.append(godot::Vector3(staff_x + 0.07f, y, 0.0f));
    }
    for (const auto &rn : rg.nodes()) {
        if (!rn.is_landmark) continue;
        ruler_lines.append(godot::Vector3(staff_x, rn.computed_value, 0.0f));
        ruler_lines.append(godot::Vector3(staff_x + 0.20f, rn.computed_value, 0.0f));
    }
    r_out.add_lines(ruler_lines, GIZMO_LINE_RULER);

    uint32_t ruler_state = GIZMO_STATE_NONE;
    if (p_view.active_handle_id == HANDLE_RULER_BASE_UNIT) {
        ruler_state |= GIZMO_STATE_DRAGGING;
        if (limit_hit) ruler_state |= GIZMO_STATE_LIMIT_REACHED;
    } else if (p_view.hovered_handle_id == HANDLE_RULER_BASE_UNIT) {
        ruler_state |= GIZMO_STATE_HOVER;
    }
    r_out.add_handle(
        HANDLE_RULER_BASE_UNIT,
        godot::Vector3(staff_x, max_h, 0.0f),
        GIZMO_LINE_RULER,
        HANDLE_SHAPE_DIAMOND,
        static_cast<real_t>(0.045),
        ruler_state,
        "Canonical Scale (BodyPlan Clamped)",
        false
    );

    // 3. Loomis Center-of-Gravity Plumb Line & Support Ring
    const auto &bal = eval.balance_report;
    const GizmoSemanticRole plumb_role = bal.is_balanced ? GIZMO_PLUMB_BALANCED : GIZMO_PLUMB_UNBALANCED;
    const godot::Vector3 cog(bal.center_of_gravity.x, bal.center_of_gravity.y, bal.center_of_gravity.z);
    const godot::Vector3 gnd(bal.plumb_ground_point.x, 0.0f, bal.plumb_ground_point.z);
    r_out.add_segment(cog, gnd, plumb_role);
    r_out.add_circle(
        godot::Vector3(bal.support_center.x, 0.005f, bal.support_center.z),
        godot::Vector3(0.0f, 1.0f, 0.0f),
        std::max(0.08f, bal.support_radius),
        20,
        plumb_role
    );

    // 4. Active Spline-Cage Volume Handles (delegated to SplineHandleKit)
    auto sc_res = inst->get_body_plan()->get_base_scaffold();
    if (sc_res.is_valid()) {
        int32_t active_cage_id = selected_cage_nodes_.has(inst_id) ? selected_cage_nodes_[inst_id] : -1;
        if (active_cage_id < 0 || !sc_res->is_node_spline_cage(active_cage_id)) {
            active_cage_id = -1;
            for (const auto &sn : nodes) {
                if (sc_res->is_node_spline_cage(static_cast<int>(sn.node_id))) {
                    active_cage_id = static_cast<int32_t>(sn.node_id);
                    break;
                }
            }
        }
        if (active_cage_id >= 0) {
            godot::Ref<SplineCageVolumeResource> cage = sc_res->get_node_spline_cage(active_cage_id);
            if (cage.is_valid()) {
                const godot::Transform3D node_xf = sc_res->get_node_world_transform(active_cage_id);
                const int m_count     = cage->get_meridian_count();
                const int total_slots = cage->get_total_spline_count();
                for (int slot = 0; slot < total_slots; ++slot) {
                    godot::Ref<Spline3DResource> sp = cage->get_spline_at_slot(slot);
                    if (sp.is_null() || sp->get_point_count() <= 0) continue;

                    const bool is_meridian = (slot < m_count);
                    const int fam_idx      = is_meridian ? slot : (slot - m_count);

                    SplineHandleEmitOptions opts{};
                    opts.handle_id_base      = SplineHandleKit::make_slot_base(slot, HANDLE_CAGE_BASE);
                    opts.local_transform     = node_xf;
                    opts.subdivisions        = 10;
                    opts.emit_aabb_cage      = false;
                    opts.emit_section_splits = false;
                    opts.anchor_radius       = static_cast<real_t>(0.028);
                    opts.tangent_radius      = static_cast<real_t>(0.020);
                    opts.curve_role_override = is_meridian ? GIZMO_HANDLE_SPLINE_ANCHOR : GIZMO_LINE_SEAM_HOLE;
                    opts.anchor_role         = is_meridian ? GIZMO_HANDLE_SPLINE_ANCHOR : GIZMO_HANDLE_SCAFFOLD;
                    opts.label_prefix        = sc_res->get_node_name(active_cage_id) + godot::String(" ") +
                                               (is_meridian ? godot::String("Meridian #") : godot::String("Latitude #")) +
                                               godot::String::num_int64(fam_idx) + godot::String(" ");
                    opts.anchor_filter = [cage, slot](int32_t p_pt_idx) -> bool {
                        return cage->is_canonical_slot_point(slot, p_pt_idx);
                    };
                    SplineHandleKit::emit_draw_list(sp, r_out, opts);
                }
            }
        }
    }
}

void CharacterScaffoldGizmo::set_selected_cage_node_id(godot::Node3D *p_target, int32_t p_node_id) {
    if (!p_target) return;
    selected_cage_nodes_[p_target->get_instance_id()] = p_node_id;
    p_target->update_gizmos();
}

int32_t CharacterScaffoldGizmo::get_selected_cage_node_id(godot::Node3D *p_target) const {
    if (!p_target) return -1;
    const uint64_t id = p_target->get_instance_id();
    return selected_cage_nodes_.has(id) ? selected_cage_nodes_[id] : -1;
}

bool CharacterScaffoldGizmo::on_handle_clicked(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    godot::BitField<godot::KeyModifierMask> p_modifiers
) {
    (void)p_modifiers;
    auto *ch = godot::Object::cast_to<LoomisCharacterNode3D>(p_target);
    if (!ch || ch->get_character_resource().is_null() || ch->get_character_resource()->get_body_plan().is_null()) {
        return false;
    }
    if (p_handle_id >= HANDLE_SCAFFOLD_NODE_BASE && p_handle_id < HANDLE_CAGE_BASE) {
        auto sc = ch->get_character_resource()->get_body_plan()->get_base_scaffold();
        const int nid = p_handle_id - HANDLE_SCAFFOLD_NODE_BASE;
        if (sc.is_valid() && sc->is_node_spline_cage(nid)) {
            selected_cage_nodes_[ch->get_instance_id()] = nid;
            ch->update_gizmos();
            return true;
        }
    }
    return false;
}

godot::String CharacterScaffoldGizmo::get_handle_name(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_secondary;
    if (p_handle_id == HANDLE_RULER_BASE_UNIT) {
        return "Canonical Unit Scale";
    }
    if (p_handle_id >= HANDLE_CAGE_BASE) {
        const int32_t slot = SplineHandleKit::resolve_slot_index(p_handle_id, HANDLE_CAGE_BASE);
        return SplineHandleKit::get_handle_name(
            p_handle_id,
            SplineHandleKit::make_slot_base(slot, HANDLE_CAGE_BASE),
            "Cage "
        );
    }
    auto *ch = godot::Object::cast_to<LoomisCharacterNode3D>(p_target);
    if (ch && ch->get_character_resource().is_valid() && ch->get_character_resource()->get_body_plan().is_valid()) {
        auto sc = ch->get_character_resource()->get_body_plan()->get_base_scaffold();
        if (sc.is_valid()) {
            return sc->get_node_name(p_handle_id - HANDLE_SCAFFOLD_NODE_BASE);
        }
    }
    return "Scaffold Volume";
}

godot::Variant CharacterScaffoldGizmo::get_handle_value(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_secondary;
    auto *ch = godot::Object::cast_to<LoomisCharacterNode3D>(p_target);
    if (!ch || ch->get_character_resource().is_null() || ch->get_character_resource()->get_body_plan().is_null()) {
        return godot::Variant();
    }
    auto inst = ch->get_character_resource();
    const auto &plan = inst->get_body_plan()->get_core_plan();

    if (p_handle_id == HANDLE_RULER_BASE_UNIT) {
        if (const auto *b = find_ruler_unit_bound(plan)) {
            return inst->get_parameter_value(godot::String::utf8(b->name.c_str()));
        }
        return static_cast<real_t>(plan.get_base_scaffold().get_ruler_graph().get_base_unit_meters());
    }

    auto sc = inst->get_body_plan()->get_base_scaffold();
    if (sc.is_valid()) {
        return sc->get_node_local_offset(p_handle_id - HANDLE_SCAFFOLD_NODE_BASE);
    }
    return godot::Vector3();
}

void CharacterScaffoldGizmo::on_handle_drag_begin(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray
) {
    (void)p_ray;
    auto *ch = godot::Object::cast_to<LoomisCharacterNode3D>(p_target);
    if (!ch || ch->get_character_resource().is_null() || ch->get_character_resource()->get_body_plan().is_null()) return;

    auto inst = ch->get_character_resource();
    const auto &plan = inst->get_body_plan()->get_core_plan();
    auto sc = inst->get_body_plan()->get_base_scaffold();

    DragState st{};
    st.handle_id       = p_handle_id;
    st.active          = true;
    st.symmetry_active = !inst->get_details_enabled() && sc.is_valid() && sc->is_bilateral_symmetry_enabled();

    if (p_handle_id == HANDLE_RULER_BASE_UNIT) {
        if (const auto *b = find_ruler_unit_bound(plan)) {
            st.param_name          = godot::String::utf8(b->name.c_str());
            st.initial_param_value = inst->get_parameter_value(st.param_name);
        }
    } else if (p_handle_id >= HANDLE_CAGE_BASE) {
        if (sc.is_valid()) {
            const uint64_t inst_id = ch->get_instance_id();
            int32_t cid = selected_cage_nodes_.has(inst_id) ? selected_cage_nodes_[inst_id] : -1;
            if (cid < 0 || !sc->is_node_spline_cage(cid)) {
                for (int i = 0; i < sc->get_node_count(); ++i) {
                    if (sc->is_node_spline_cage(i)) { cid = i; break; }
                }
            }
            const int32_t slot = SplineHandleKit::resolve_slot_index(p_handle_id, HANDLE_CAGE_BASE);
            auto cage = sc->get_node_spline_cage(cid);
            if (cage.is_valid()) {
                auto sp = cage->get_spline_at_slot(slot);
                if (sp.is_valid()) {
                    st.is_cage_drag          = true;
                    st.cage_node_id          = cid;
                    st.cage_slot_idx         = slot;
                    st.initial_cage_snapshot = cage->get_snapshot_state();
                    if (st.symmetry_active) {
                        st.partner_node_id = sc->get_node_symmetry_partner_id(cid);
                        if (st.partner_node_id >= 0 && sc->is_node_spline_cage(st.partner_node_id)) {
                            auto partner_cage = sc->get_node_spline_cage(st.partner_node_id);
                            if (partner_cage.is_valid()) {
                                st.initial_partner_cage_snapshot = partner_cage->get_snapshot_state();
                            }
                        }
                    }
                    SplineHandleKit::begin_drag(sp, p_handle_id, st.spline_state, SplineHandleKit::make_slot_base(slot, HANDLE_CAGE_BASE));
                }
            }
        }
    } else {
        if (sc.is_valid()) {
            const int nid = p_handle_id - HANDLE_SCAFFOLD_NODE_BASE;
            st.initial_offset = sc->get_node_local_offset(nid);
            if (st.symmetry_active) {
                st.partner_node_id = sc->get_node_symmetry_partner_id(nid);
                if (st.partner_node_id >= 0) {
                    st.initial_partner_offset = sc->get_node_local_offset(st.partner_node_id);
                }
            }
        }
    }
    active_drags_[ch->get_instance_id()] = st;
}

void CharacterScaffoldGizmo::on_handle_drag_update(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray,
    godot::BitField<godot::KeyModifierMask> p_modifiers
) {
    (void)p_modifiers;
    if (!p_ray.is_valid() || !p_ray.camera) return;
    auto *ch = godot::Object::cast_to<LoomisCharacterNode3D>(p_target);
    if (!ch || ch->get_character_resource().is_null() || ch->get_character_resource()->get_body_plan().is_null()) return;

    auto inst        = ch->get_character_resource();
    auto bp_res      = inst->get_body_plan();
    const auto &plan = bp_res->get_core_plan();
    const uint64_t inst_id = ch->get_instance_id();

    if (p_handle_id == HANDLE_RULER_BASE_UNIT) {
        const auto *bound = find_ruler_unit_bound(plan);
        if (!bound) return;

        const godot::Transform3D gt = ch->get_global_transform();
        const auto &rg = plan.get_base_scaffold().get_ruler_graph();
        float max_h = rg.get_base_unit_meters();
        for (const auto &rn : rg.nodes()) {
            if (rn.is_landmark) max_h = std::max(max_h, rn.computed_value);
        }
        const float height_per_unit = std::max(1.0f, max_h / std::max(0.05f, rg.get_base_unit_meters()));

        const godot::Vector3 staff_world = gt.xform(godot::Vector3(-0.85f, max_h, 0.0f));
        const godot::Vector3 cam_fwd     = -p_ray.camera->get_global_transform().basis.get_column(2);
        const godot::Plane drag_plane(cam_fwd, staff_world);

        godot::Vector3 hit;
        if (drag_plane.intersects_ray(p_ray.origin, p_ray.normal, &hit)) {
            const godot::Vector3 local_hit = gt.affine_inverse().xform(hit);
            const float proposed_unit      = static_cast<float>(local_hit.y) / height_per_unit;
            const float clamped_unit       = std::clamp(proposed_unit, bound->min_value, bound->max_value);
            const bool hit_limit           = (std::abs(clamped_unit - proposed_unit) > 1e-4f);
            if (active_drags_.has(inst_id)) {
                active_drags_[inst_id].limit_reached = hit_limit;
            }
            inst->set_parameter_value(godot::String::utf8(bound->name.c_str()), static_cast<real_t>(clamped_unit));
        }
        return;
    }

    // Spline-cage control point drag via SplineHandleKit
    if (p_handle_id >= HANDLE_CAGE_BASE) {
        auto sc = bp_res->get_base_scaffold();
        if (sc.is_null()) return;
        if (!active_drags_.has(inst_id)) {
            on_handle_drag_begin(p_target, p_handle_id, p_ray);
        }
        if (!active_drags_.has(inst_id) || !active_drags_[inst_id].is_cage_drag) return;

        DragState &st = active_drags_[inst_id];
        auto cage = sc->get_node_spline_cage(st.cage_node_id);
        if (cage.is_null()) return;
        auto sp = cage->get_spline_at_slot(st.cage_slot_idx);
        if (sp.is_null()) return;

        const bool mirror_cage = st.symmetry_active && st.partner_node_id >= 0;

        SplineHandleDragOptions opts{};
        opts.handle_id_base  = SplineHandleKit::make_slot_base(st.cage_slot_idx, HANDLE_CAGE_BASE);
        opts.local_transform = sc->get_node_world_transform(st.cage_node_id);
        opts.modifiers       = p_modifiers;
        opts.on_point_mutated_cb = [cage, sc, cid = st.cage_node_id, slot = st.cage_slot_idx, mirror_cage](
            SplineHandleKind p_kind,
            int32_t p_pt_idx,
            const godot::Vector3 &p_applied
        ) {
            if (p_kind == SplineHandleKind::ANCHOR) {
                cage->propagate_slot_point_edit(slot, p_pt_idx, p_applied, true);
            } else {
                sc->sync_node_cage_to_core(cid);
            }
            if (mirror_cage) {
                sc->mirror_node_spline_cage_to_partner(cid);
            }
        };

        const SplineHandleUpdateResult res = SplineHandleKit::update_drag(
            ch,
            sp,
            p_handle_id,
            p_ray,
            st.spline_state,
            opts
        );
        if (res.mutated) {
            ch->update_gizmos();
        }
        return;
    }

    // Scaffold volume offset drag clamped within BodyPlan tolerance envelope
    auto sc = bp_res->get_base_scaffold();
    if (sc.is_null()) return;

    const int nid = p_handle_id - HANDLE_SCAFFOLD_NODE_BASE;
    const godot::Transform3D gt = ch->get_global_transform();
    const godot::Vector3 cur_world = gt.xform(sc->get_node_world_position(nid));
    const godot::Vector3 cam_fwd   = -p_ray.camera->get_global_transform().basis.get_column(2);
    const godot::Plane drag_plane(cam_fwd, cur_world);

    godot::Vector3 hit;
    if (drag_plane.intersects_ray(p_ray.origin, p_ray.normal, &hit)) {
        const godot::Vector3 delta_world = hit - cur_world;
        const godot::Vector3 delta_local = gt.basis.inverse().xform(delta_world);
        godot::Vector3 proposed = sc->get_node_local_offset(nid) + delta_local;

        // Clamp deviation from initial offset against BodyPlan anatomical drift limit (default +/-0.35m)
        const real_t max_drift = static_cast<real_t>(0.35);
        bool hit_limit = false;
        bool sym_active = !inst->get_details_enabled() && sc->is_bilateral_symmetry_enabled();
        if (active_drags_.has(inst_id)) {
            const godot::Vector3 base_off = active_drags_[inst_id].initial_offset;
            const godot::Vector3 diff     = proposed - base_off;
            if (diff.length() > max_drift) {
                proposed  = base_off + diff.normalized() * max_drift;
                hit_limit = true;
            }
            active_drags_[inst_id].limit_reached = hit_limit;
            sym_active = active_drags_[inst_id].symmetry_active;
        }
        sc->set_node_local_offset_symmetrical(nid, proposed, sym_active);
    }
}

void CharacterScaffoldGizmo::on_handle_drag_commit(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_cancel
) {
    (void)p_handle_id;
    auto *ch = godot::Object::cast_to<LoomisCharacterNode3D>(p_target);
    if (!ch || ch->get_character_resource().is_null() || ch->get_character_resource()->get_body_plan().is_null()) return;

    const uint64_t inst_id = ch->get_instance_id();
    if (!active_drags_.has(inst_id)) return;
    const DragState st = active_drags_[inst_id];
    active_drags_.erase(inst_id);
    if (!st.active) return;

    auto inst   = ch->get_character_resource();
    auto bp_res = inst->get_body_plan();
    godot::Ref<IdeamUndoRedo> ur = characters::detail::resolve_characters_undo_redo(resolve_undo_redo());

    if (st.handle_id == HANDLE_RULER_BASE_UNIT) {
        if (st.param_name.is_empty()) return;
        if (p_cancel) {
            inst->set_parameter_value(st.param_name, st.initial_param_value);
            return;
        }
        const real_t final_val = inst->get_parameter_value(st.param_name);
        inst->set_parameter_value(st.param_name, st.initial_param_value);
        inst->set_undo_redo(ur);
        inst->commit_set_parameter_value(st.param_name, final_val);
        return;
    }

    auto sc = bp_res->get_base_scaffold();
    if (sc.is_null()) return;

    if (st.is_cage_drag) {
        auto cage = sc->get_node_spline_cage(st.cage_node_id);
        if (cage.is_valid()) {
            cage->set_undo_redo(ur);
            if (p_cancel) {
                cage->apply_snapshot_state(st.initial_cage_snapshot);
                if (st.symmetry_active && st.partner_node_id >= 0 && !st.initial_partner_cage_snapshot.is_empty()) {
                    auto pcage = sc->get_node_spline_cage(st.partner_node_id);
                    if (pcage.is_valid()) {
                        pcage->apply_snapshot_state(st.initial_partner_cage_snapshot);
                        sc->sync_node_cage_to_core(st.partner_node_id);
                    }
                }
            } else {
                cage->rebuild_junction_pins();
                cage->commit_snapshot_action(
                    st.symmetry_active ? "Sculpt Symmetrical Loomis Spline Cage" : "Sculpt Loomis Spline Cage via Gizmo",
                    st.initial_cage_snapshot,
                    cage->get_snapshot_state()
                );
                if (st.symmetry_active && st.partner_node_id >= 0) {
                    sc->mirror_node_spline_cage_to_partner(st.cage_node_id);
                }
            }
            sc->sync_node_cage_to_core(st.cage_node_id);
        }
        ch->update_gizmos();
        return;
    }

    const int nid = st.handle_id - HANDLE_SCAFFOLD_NODE_BASE;
    if (p_cancel) {
        sc->set_node_local_offset(nid, st.initial_offset);
        if (st.symmetry_active && st.partner_node_id >= 0) {
            sc->set_node_local_offset(st.partner_node_id, st.initial_partner_offset);
        }
        return;
    }
    const godot::Vector3 final_off = sc->get_node_local_offset(nid);
    sc->set_node_local_offset(nid, st.initial_offset);
    if (st.symmetry_active && st.partner_node_id >= 0) {
        sc->set_node_local_offset(st.partner_node_id, st.initial_partner_offset);
    }
    sc->set_undo_redo(ur);
    sc->commit_set_node_local_offset_symmetrical(nid, final_off, st.symmetry_active);
}

} // namespace ideam::godot_ext
