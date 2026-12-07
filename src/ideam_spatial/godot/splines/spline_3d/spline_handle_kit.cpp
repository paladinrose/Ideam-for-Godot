#include "godot/splines/spline_3d/spline_handle_kit.h"
#include "godot/tools/tool_registry.h"

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif

#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/plane.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

DecodedSplineHandle SplineHandleKit::decode_handle_id(
    int32_t p_raw_handle_id,
    int32_t p_handle_base
) noexcept {
    const int32_t local_id = p_raw_handle_id - p_handle_base;
    if (local_id < 0 || local_id >= HANDLE_BLOCK_STRIDE) {
        return DecodedSplineHandle{};
    }
    if (local_id == HANDLE_AABB_SCALE_OFFSET) {
        return DecodedSplineHandle{SplineHandleKind::AABB_SCALE, 0};
    }
    if (local_id == HANDLE_AABB_ROTATE_Y_OFFSET) {
        return DecodedSplineHandle{SplineHandleKind::AABB_ROTATE_Y, 0};
    }
    if (local_id >= HANDLE_SECTION_SPLIT_OFFSET && local_id < HANDLE_AABB_SCALE_OFFSET) {
        return DecodedSplineHandle{SplineHandleKind::SECTION_SPLIT, local_id - HANDLE_SECTION_SPLIT_OFFSET};
    }
    if (local_id >= HANDLE_FORE_OFFSET && local_id < HANDLE_SECTION_SPLIT_OFFSET) {
        return DecodedSplineHandle{SplineHandleKind::FORE_TANGENT, local_id - HANDLE_FORE_OFFSET};
    }
    if (local_id >= HANDLE_BACK_OFFSET && local_id < HANDLE_FORE_OFFSET) {
        return DecodedSplineHandle{SplineHandleKind::BACK_TANGENT, local_id - HANDLE_BACK_OFFSET};
    }
    if (local_id >= HANDLE_ANCHOR_OFFSET && local_id < HANDLE_BACK_OFFSET) {
        return DecodedSplineHandle{SplineHandleKind::ANCHOR, local_id - HANDLE_ANCHOR_OFFSET};
    }
    return DecodedSplineHandle{};
}

GizmoSemanticRole SplineHandleKit::role_for_curve_type(
    SplineCurveType p_type,
    bool p_selected
) noexcept {
    if (p_selected) {
        return GIZMO_SNAP_PREVIEW;
    }
    switch (p_type) {
        case CURVE_LINEAR:
            return GIZMO_LINE_AXIS_NORMAL;
        case CURVE_CUBIC_BEZIER:
            return GIZMO_HANDLE_SPLINE_TANGENT;
        case CURVE_STEP:
            return GIZMO_HANDLE_FEATURE_MAJOR;
        case CURVE_CATMULL_ROM:
        default:
            return GIZMO_HANDLE_SPLINE_ANCHOR;
    }
}

godot::Vector3 SplineHandleKit::project_ray_to_spline_plane(
    const godot::Node3D *p_target,
    const godot::Transform3D &p_spline_to_target,
    const GizmoRay &p_ray,
    const godot::Vector3 &p_plane_origin_spline
) {
    if (!p_target || !p_ray.is_valid()) {
        return p_plane_origin_spline;
    }

    const godot::Transform3D spline_to_world = p_target->get_global_transform() * p_spline_to_target;
    const godot::Transform3D world_to_spline = spline_to_world.affine_inverse();

    const godot::Vector3 plane_origin_world = spline_to_world.xform(p_plane_origin_spline);
    godot::Vector3 plane_normal_world = -p_ray.normal.normalized();
    if (p_ray.camera) {
        plane_normal_world = -p_ray.camera->get_global_transform().basis.get_column(2).normalized();
    }

    const godot::Plane view_plane(plane_normal_world, plane_origin_world);
    godot::Vector3 hit_world = plane_origin_world;
    if (view_plane.intersects_ray(p_ray.origin, p_ray.normal, &hit_world)) {
        return world_to_spline.xform(hit_world);
    }
    return p_plane_origin_spline;
}

void SplineHandleKit::emit_draw_list(
    const godot::Ref<Spline3DResource> &p_spline,
    IdeamGizmoDrawList &r_out,
    const SplineHandleEmitOptions &p_opts
) {
    if (p_spline.is_null() || p_spline->get_point_count() <= 0) {
        return;
    }

    const int pt_count  = p_spline->get_point_count();
    const int sec_count = p_spline->get_section_count();
    const int subdivs   = std::clamp(p_opts.subdivisions, 2, 64);
    const godot::Transform3D &xf = p_opts.local_transform;

    // 1. Curve sections with semantic curve-type (or override) roles
    if (p_opts.emit_curve) {
        for (int s = 0; s < sec_count; ++s) {
            const SplineCurveType ctype = p_spline->get_section_curve_type(s);
            if (ctype == CURVE_NONE) continue;

            godot::PackedVector3Array sec_pts;
            sec_pts.resize(subdivs + 1);
            for (int step = 0; step <= subdivs; ++step) {
                const real_t local_t = static_cast<real_t>(step) / static_cast<real_t>(subdivs);
                sec_pts.set(step, xf.xform(p_spline->sample_section(s, local_t)));
            }

            const bool is_selected = (s == p_opts.selected_section_index);
            const GizmoSemanticRole role = (!is_selected && p_opts.curve_role_override != GIZMO_ROLE_DEFAULT)
                ? p_opts.curve_role_override
                : role_for_curve_type(ctype, is_selected);
            r_out.add_polyline(sec_pts, false, role, p_opts.state_flags);
        }
    }

    // 2. Anchor points and tangent stalks
    if (p_opts.emit_anchors || p_opts.emit_tangents) {
        for (int i = 0; i < pt_count; ++i) {
            if (p_opts.anchor_filter && !p_opts.anchor_filter(i)) {
                continue;
            }

            const godot::Vector3 anchor_spline = p_spline->get_point_position(i);
            const godot::Vector3 anchor_target = xf.xform(anchor_spline);

            if (p_opts.emit_anchors) {
                r_out.add_handle(
                    p_opts.handle_id_base + HANDLE_ANCHOR_OFFSET + i,
                    anchor_target,
                    p_opts.anchor_role,
                    HANDLE_SHAPE_SPHERE,
                    p_opts.anchor_radius,
                    p_opts.state_flags,
                    p_opts.label_prefix + godot::String("Point #") + godot::String::num_int64(i),
                    false
                );
            }

            if (p_opts.emit_tangents && p_spline->get_point_use_back_handle(i)) {
                const godot::Vector3 bh_target = xf.xform(anchor_spline + p_spline->get_point_back_handle(i));
                r_out.add_segment(anchor_target, bh_target, GIZMO_HANDLE_SPLINE_TANGENT, p_opts.state_flags);
                r_out.add_handle(
                    p_opts.handle_id_base + HANDLE_BACK_OFFSET + i,
                    bh_target,
                    GIZMO_HANDLE_SPLINE_TANGENT,
                    HANDLE_SHAPE_DIAMOND,
                    p_opts.tangent_radius,
                    p_opts.state_flags,
                    p_opts.label_prefix + godot::String("Back Tangent #") + godot::String::num_int64(i),
                    true
                );
            }

            if (p_opts.emit_tangents && p_spline->get_point_use_fore_handle(i)) {
                const godot::Vector3 fh_target = xf.xform(anchor_spline + p_spline->get_point_fore_handle(i));
                r_out.add_segment(anchor_target, fh_target, GIZMO_HANDLE_SPLINE_TANGENT, p_opts.state_flags);
                r_out.add_handle(
                    p_opts.handle_id_base + HANDLE_FORE_OFFSET + i,
                    fh_target,
                    GIZMO_HANDLE_SPLINE_TANGENT,
                    HANDLE_SHAPE_DIAMOND,
                    p_opts.tangent_radius,
                    p_opts.state_flags,
                    p_opts.label_prefix + godot::String("Fore Tangent #") + godot::String::num_int64(i),
                    true
                );
            }
        }
    }

    // 3. Section midpoint split handles
    if (p_opts.emit_section_splits) {
        for (int s = 0; s < sec_count; ++s) {
            if (p_spline->get_section_curve_type(s) == CURVE_NONE) continue;
            const godot::Vector3 mid_pt = xf.xform(p_spline->sample_section(s, static_cast<real_t>(0.5)));
            r_out.add_handle(
                p_opts.handle_id_base + HANDLE_SECTION_SPLIT_OFFSET + s,
                mid_pt,
                GIZMO_SNAP_PREVIEW,
                HANDLE_SHAPE_CUBE,
                p_opts.split_radius,
                p_opts.state_flags,
                p_opts.label_prefix + godot::String("Split Section #") + godot::String::num_int64(s),
                true
            );
        }
    }

    // 4. Optional Bishop / Up-Vector Coordinate Frame Triads
    if (p_opts.emit_bishop_frames && sec_count > 0) {
        const godot::TypedArray<godot::Transform3D> frames = p_spline->compute_bishop_transforms(
            std::max(2, subdivs / 2),
            p_opts.up_vector
        );
        const float axis_len = static_cast<float>(p_opts.bishop_axis_length);
        for (int i = 0; i < frames.size(); ++i) {
            const godot::Transform3D frame_target = xf * godot::Transform3D(frames[i]);
            const godot::Vector3 o = frame_target.origin;
            r_out.add_segment(o, o + frame_target.basis.get_column(0).normalized() * axis_len, GIZMO_LINE_AXIS_TANGENT, p_opts.state_flags);
            r_out.add_segment(o, o + frame_target.basis.get_column(1).normalized() * axis_len, GIZMO_PLUMB_BALANCED, p_opts.state_flags);
            r_out.add_segment(o, o + frame_target.basis.get_column(2).normalized() * axis_len, GIZMO_LINE_AXIS_NORMAL, p_opts.state_flags);
        }
    }

    // 5. Optional AABB Rotate/Scale Cage
    if (p_opts.emit_aabb_cage && pt_count >= 2) {
        const godot::AABB box = p_spline->get_aabb(false);
        if (box.size.length_squared() > 1e-5f) {
            r_out.add_wire_box(
                xf.xform(box.get_center()),
                box.size * 0.5f,
                xf.basis,
                GIZMO_LINE_CLEARANCE,
                p_opts.state_flags
            );

            const godot::Vector3 p1 = xf.xform(box.position + box.size);
            r_out.add_handle(
                p_opts.handle_id_base + HANDLE_AABB_SCALE_OFFSET,
                p1,
                GIZMO_HANDLE_SCAFFOLD,
                HANDLE_SHAPE_CUBE,
                p_opts.aabb_handle_radius,
                p_opts.state_flags,
                p_opts.label_prefix + godot::String("Scale Spline3D AABB"),
                true
            );

            const godot::Vector3 center = box.get_center();
            const godot::Vector3 rot_local(
                center.x + std::max(0.5f, box.size.x * 0.5f + 0.35f),
                center.y,
                center.z
            );
            r_out.add_handle(
                p_opts.handle_id_base + HANDLE_AABB_ROTATE_Y_OFFSET,
                xf.xform(rot_local),
                GIZMO_LINE_RULER,
                HANDLE_SHAPE_RING,
                p_opts.aabb_handle_radius,
                p_opts.state_flags,
                p_opts.label_prefix + godot::String("Rotate Spline3D Y-Axis"),
                true
            );
        }
    }
}

godot::String SplineHandleKit::get_handle_name(
    int32_t p_handle_id,
    int32_t p_handle_base,
    const godot::String &p_label_prefix
) {
    const DecodedSplineHandle decoded = decode_handle_id(p_handle_id, p_handle_base);
    switch (decoded.kind) {
        case SplineHandleKind::AABB_SCALE:
            return p_label_prefix + godot::String("Scale Spline3D AABB");
        case SplineHandleKind::AABB_ROTATE_Y:
            return p_label_prefix + godot::String("Rotate Spline3D Y-Axis");
        case SplineHandleKind::SECTION_SPLIT:
            return p_label_prefix + godot::String("Split Section #") + godot::String::num_int64(decoded.index);
        case SplineHandleKind::FORE_TANGENT:
            return p_label_prefix + godot::String("Fore Tangent #") + godot::String::num_int64(decoded.index);
        case SplineHandleKind::BACK_TANGENT:
            return p_label_prefix + godot::String("Back Tangent #") + godot::String::num_int64(decoded.index);
        case SplineHandleKind::ANCHOR:
            return p_label_prefix + godot::String("Spline3D Point #") + godot::String::num_int64(decoded.index);
        case SplineHandleKind::INVALID:
        default:
            return godot::String("Handle");
    }
}

godot::Variant SplineHandleKit::get_handle_value(
    const godot::Ref<Spline3DResource> &p_spline,
    int32_t p_handle_id,
    int32_t p_handle_base
) {
    if (p_spline.is_null()) {
        return godot::Variant();
    }

    const DecodedSplineHandle decoded = decode_handle_id(p_handle_id, p_handle_base);
    switch (decoded.kind) {
        case SplineHandleKind::AABB_SCALE:
        case SplineHandleKind::AABB_ROTATE_Y:
        case SplineHandleKind::SECTION_SPLIT:
            return p_spline->get_snapshot_state();
        case SplineHandleKind::FORE_TANGENT:
            if (decoded.index >= 0 && decoded.index < p_spline->get_point_count()) {
                return p_spline->get_point_fore_handle(decoded.index);
            }
            return godot::Variant();
        case SplineHandleKind::BACK_TANGENT:
            if (decoded.index >= 0 && decoded.index < p_spline->get_point_count()) {
                return p_spline->get_point_back_handle(decoded.index);
            }
            return godot::Variant();
        case SplineHandleKind::ANCHOR:
            if (decoded.index >= 0 && decoded.index < p_spline->get_point_count()) {
                return p_spline->get_point_position(decoded.index);
            }
            return godot::Variant();
        case SplineHandleKind::INVALID:
        default:
            return godot::Variant();
    }
}

bool SplineHandleKit::begin_drag(
    const godot::Ref<Spline3DResource> &p_spline,
    int32_t p_handle_id,
    SplineHandleDragState &r_state,
    int32_t p_handle_base
) {
    if (p_spline.is_null()) {
        return false;
    }
    const DecodedSplineHandle decoded = decode_handle_id(p_handle_id, p_handle_base);
    if (!decoded.is_valid()) {
        return false;
    }

    r_state                  = SplineHandleDragState{};
    r_state.initial_snapshot = p_spline->get_snapshot_state();
    r_state.initial_aabb     = p_spline->get_aabb(false);
    r_state.initial_value    = get_handle_value(p_spline, p_handle_id, p_handle_base);
    r_state.handle_id_base   = p_handle_base;
    r_state.active           = true;

    if (decoded.kind == SplineHandleKind::AABB_SCALE) {
        r_state.initial_handle_pos = r_state.initial_aabb.position + r_state.initial_aabb.size;
    } else if (decoded.kind == SplineHandleKind::AABB_ROTATE_Y) {
        const godot::Vector3 c = r_state.initial_aabb.get_center();
        r_state.initial_handle_pos = godot::Vector3(
            c.x + std::max(0.5f, r_state.initial_aabb.size.x * 0.5f + 0.35f),
            c.y,
            c.z
        );
    } else if (decoded.kind == SplineHandleKind::SECTION_SPLIT &&
               decoded.index >= 0 && decoded.index < p_spline->get_section_count()) {
        r_state.initial_handle_pos = p_spline->sample_section(decoded.index, static_cast<real_t>(0.5));
    }
    return true;
}

SplineHandleUpdateResult SplineHandleKit::update_drag(
    const godot::Node3D *p_target,
    const godot::Ref<Spline3DResource> &p_spline,
    int32_t p_handle_id,
    const GizmoRay &p_ray,
    SplineHandleDragState &r_state,
    const SplineHandleDragOptions &p_opts
) {
    SplineHandleUpdateResult res{};
    if (!p_target || p_spline.is_null() || !p_ray.is_valid()) {
        return res;
    }

    const DecodedSplineHandle decoded = decode_handle_id(p_handle_id, p_opts.handle_id_base);
    if (!decoded.is_valid()) {
        return res;
    }

    if (!r_state.active) {
        begin_drag(p_spline, p_handle_id, r_state, p_opts.handle_id_base);
    }

    res.handled = true;
    res.kind    = decoded.kind;
    res.index   = decoded.index;

    switch (decoded.kind) {
        case SplineHandleKind::AABB_SCALE: {
            p_spline->apply_snapshot_state(r_state.initial_snapshot);
            const godot::Vector3 center = r_state.initial_aabb.get_center();
            const godot::Vector3 hit    = project_ray_to_spline_plane(p_target, p_opts.local_transform, p_ray, r_state.initial_handle_pos);
            const godot::Vector3 half0  = r_state.initial_handle_pos - center;
            const godot::Vector3 half1  = hit - center;

            const godot::Vector3 scale_vec(
                (std::abs(half0.x) > 1e-3f) ? std::clamp(half1.x / half0.x, 0.05f, 20.0f) : 1.0f,
                (std::abs(half0.y) > 1e-3f) ? std::clamp(half1.y / half0.y, 0.05f, 20.0f) : 1.0f,
                (std::abs(half0.z) > 1e-3f) ? std::clamp(half1.z / half0.z, 0.05f, 20.0f) : 1.0f
            );
            p_spline->scale_spline(scale_vec);
            res.mutated   = true;
            res.new_value = scale_vec;
            if (p_opts.on_point_mutated_cb) {
                p_opts.on_point_mutated_cb(decoded.kind, decoded.index, scale_vec);
            }
            return res;
        }

        case SplineHandleKind::AABB_ROTATE_Y: {
            p_spline->apply_snapshot_state(r_state.initial_snapshot);
            const godot::Vector3 center = r_state.initial_aabb.get_center();
            const godot::Vector3 hit    = project_ray_to_spline_plane(p_target, p_opts.local_transform, p_ray, r_state.initial_handle_pos);
            const godot::Vector3 rel    = hit - center;
            const float yaw_rad         = std::atan2(-rel.z, rel.x);
            const godot::Vector3 euler(0.0f, yaw_rad, 0.0f);
            p_spline->rotate_spline(euler);
            res.mutated   = true;
            res.new_value = euler;
            if (p_opts.on_point_mutated_cb) {
                p_opts.on_point_mutated_cb(decoded.kind, decoded.index, euler);
            }
            return res;
        }

        case SplineHandleKind::SECTION_SPLIT: {
            res.selected_section = decoded.index;
            return res;
        }

        case SplineHandleKind::FORE_TANGENT: {
            if (decoded.index < 0 || decoded.index >= p_spline->get_point_count()) {
                return res;
            }
            res.selected_point = decoded.index;
            const godot::Vector3 anchor = p_spline->get_point_position(decoded.index);
            const godot::Vector3 cur_w  = anchor + p_spline->get_point_fore_handle(decoded.index);
            godot::Vector3 new_rel      = project_ray_to_spline_plane(p_target, p_opts.local_transform, p_ray, cur_w) - anchor;
            bool clamped = false;
            if (p_opts.clamp_position_cb) {
                new_rel = p_opts.clamp_position_cb(decoded.kind, decoded.index, new_rel, clamped);
            }
            r_state.limit_reached = clamped;
            res.limit_reached     = clamped;
            p_spline->set_point_fore_handle(decoded.index, new_rel, true);
            res.mutated   = true;
            res.new_value = new_rel;
            if (p_opts.on_point_mutated_cb) {
                p_opts.on_point_mutated_cb(decoded.kind, decoded.index, new_rel);
            }
            return res;
        }

        case SplineHandleKind::BACK_TANGENT: {
            if (decoded.index < 0 || decoded.index >= p_spline->get_point_count()) {
                return res;
            }
            res.selected_point = decoded.index;
            const godot::Vector3 anchor = p_spline->get_point_position(decoded.index);
            const godot::Vector3 cur_w  = anchor + p_spline->get_point_back_handle(decoded.index);
            godot::Vector3 new_rel      = project_ray_to_spline_plane(p_target, p_opts.local_transform, p_ray, cur_w) - anchor;
            bool clamped = false;
            if (p_opts.clamp_position_cb) {
                new_rel = p_opts.clamp_position_cb(decoded.kind, decoded.index, new_rel, clamped);
            }
            r_state.limit_reached = clamped;
            res.limit_reached     = clamped;
            p_spline->set_point_back_handle(decoded.index, new_rel, true);
            res.mutated   = true;
            res.new_value = new_rel;
            if (p_opts.on_point_mutated_cb) {
                p_opts.on_point_mutated_cb(decoded.kind, decoded.index, new_rel);
            }
            return res;
        }

        case SplineHandleKind::ANCHOR: {
            if (decoded.index < 0 || decoded.index >= p_spline->get_point_count()) {
                return res;
            }
            res.selected_point = decoded.index;
            const godot::Vector3 cur_pos = p_spline->get_point_position(decoded.index);
            godot::Vector3 new_pos       = project_ray_to_spline_plane(p_target, p_opts.local_transform, p_ray, cur_pos);
            bool clamped = false;
            if (p_opts.clamp_position_cb) {
                new_pos = p_opts.clamp_position_cb(decoded.kind, decoded.index, new_pos, clamped);
            }
            r_state.limit_reached = clamped;
            res.limit_reached     = clamped;
            p_spline->set_point_position(decoded.index, new_pos);
            res.mutated   = true;
            res.new_value = new_pos;
            if (p_opts.on_point_mutated_cb) {
                p_opts.on_point_mutated_cb(decoded.kind, decoded.index, new_pos);
            }
            return res;
        }

        case SplineHandleKind::INVALID:
        default:
            return res;
    }
}


godot::Ref<IdeamUndoRedo> SplineHandleKit::resolve_fallback_undo_redo(
    const godot::Ref<IdeamUndoRedo> &p_primary
) {
    if (p_primary.is_valid()) {
        return p_primary;
    }
#ifdef TOOLS_ENABLED
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
        if (hook->service_ptr) {
            auto *ed_ur = static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr);
            godot::Ref<IdeamUndoRedo> ur;
            ur.instantiate();
            ur->set_editor_undo_redo(ed_ur);
            return ur;
        }
    }
#endif
    return godot::Ref<IdeamUndoRedo>();
}

bool SplineHandleKit::commit_drag(
    const godot::Ref<Spline3DResource> &p_spline,
    int32_t p_handle_id,
    bool p_cancel,
    SplineHandleDragState &r_state,
    const godot::Ref<IdeamUndoRedo> &p_fallback_undo_redo,
    const SplineHandleCommitOptions &p_opts
) {
    if (p_spline.is_null()) {
        r_state.active = false;
        return false;
    }

    const DecodedSplineHandle decoded = decode_handle_id(p_handle_id, p_opts.handle_id_base);
    if (!decoded.is_valid()) {
        return false;
    }

    const bool had_state = r_state.active;
    const SplineHandleDragState st = r_state;
    r_state = SplineHandleDragState{};

    if (p_opts.commit_to_spline_undo && p_spline->get_undo_redo().is_null() && p_fallback_undo_redo.is_valid()) {
        p_spline->set_undo_redo(p_fallback_undo_redo);
    }

    switch (decoded.kind) {
        case SplineHandleKind::AABB_SCALE:
        case SplineHandleKind::AABB_ROTATE_Y: {
            if (p_cancel && had_state) {
                p_spline->apply_snapshot_state(st.initial_snapshot);
            } else if (had_state && p_opts.commit_to_spline_undo) {
                const godot::String action_name = (decoded.kind == SplineHandleKind::AABB_SCALE)
                    ? (godot::String("Scale ") + p_opts.action_prefix + godot::String(" via Gizmo"))
                    : (godot::String("Rotate ") + p_opts.action_prefix + godot::String(" via Gizmo"));
                p_spline->commit_snapshot_action(action_name, st.initial_snapshot, p_spline->get_snapshot_state());
            }
            return true;
        }

        case SplineHandleKind::SECTION_SPLIT: {
            const int sec_idx = decoded.index;
            if (!p_cancel && sec_idx >= 0 && sec_idx < p_spline->get_section_count()) {
                const godot::Vector3 mid_pt    = p_spline->sample_section(sec_idx, static_cast<real_t>(0.5));
                const SplineCurveType ctype    = p_spline->get_section_curve_type(sec_idx);
                const real_t half_weight       = std::max(static_cast<real_t>(0.01), p_spline->get_section_weight(sec_idx) * static_cast<real_t>(0.5));
                const godot::Dictionary before = p_spline->get_snapshot_state();

                int32_t inserted_index = -1;
                p_spline->set_section_weight(sec_idx, half_weight);
                if (sec_idx == p_spline->get_point_count() - 1 && p_spline->get_wrap()) {
                    p_spline->add_point(mid_pt, ctype, half_weight);
                    inserted_index = p_spline->get_point_count() - 1;
                } else {
                    p_spline->insert_point(sec_idx + 1, mid_pt, ctype, half_weight);
                    inserted_index = sec_idx + 1;
                }

                if (p_opts.on_section_split_cb && inserted_index >= 0) {
                    p_opts.on_section_split_cb(inserted_index);
                }
                if (p_opts.commit_to_spline_undo) {
                    p_spline->commit_snapshot_action(
                        godot::String("Split ") + p_opts.action_prefix + godot::String(" Section via Gizmo"),
                        before,
                        p_spline->get_snapshot_state()
                    );
                }
            }
            return true;
        }

        case SplineHandleKind::FORE_TANGENT: {
            if (decoded.index >= 0 && decoded.index < p_spline->get_point_count() && had_state) {
                const godot::Vector3 prev_h = st.initial_value;
                const godot::Vector3 cur_h  = p_spline->get_point_fore_handle(decoded.index);
                if (p_cancel) {
                    p_spline->set_point_fore_handle(decoded.index, prev_h, true);
                } else if (p_opts.commit_to_spline_undo) {
                    p_spline->set_point_fore_handle(decoded.index, prev_h, true);
                    p_spline->commit_set_point_fore_handle(decoded.index, cur_h, true);
                }
            }
            return true;
        }

        case SplineHandleKind::BACK_TANGENT: {
            if (decoded.index >= 0 && decoded.index < p_spline->get_point_count() && had_state) {
                const godot::Vector3 prev_h = st.initial_value;
                const godot::Vector3 cur_h  = p_spline->get_point_back_handle(decoded.index);
                if (p_cancel) {
                    p_spline->set_point_back_handle(decoded.index, prev_h, true);
                } else if (p_opts.commit_to_spline_undo) {
                    p_spline->set_point_back_handle(decoded.index, prev_h, true);
                    p_spline->commit_set_point_back_handle(decoded.index, cur_h, true);
                }
            }
            return true;
        }

        case SplineHandleKind::ANCHOR: {
            if (decoded.index >= 0 && decoded.index < p_spline->get_point_count() && had_state) {
                const godot::Vector3 prev_pos = st.initial_value;
                const godot::Vector3 cur_pos  = p_spline->get_point_position(decoded.index);
                if (p_cancel) {
                    p_spline->set_point_position(decoded.index, prev_pos);
                } else if (p_opts.commit_to_spline_undo) {
                    p_spline->set_point_position(decoded.index, prev_pos);
                    p_spline->commit_set_point_position(decoded.index, cur_pos);
                }
            }
            return true;
        }

        case SplineHandleKind::INVALID:
        default:
            return false;
    }
}

} // namespace ideam::godot_ext
