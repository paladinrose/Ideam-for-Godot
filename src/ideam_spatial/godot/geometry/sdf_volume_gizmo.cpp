#include "godot/geometry/sdf_volume_gizmo.h"

#include "godot/geometry/resources/sdf_field_resource.h"
#include "godot/splines/spline_2d/spline_2d_resource.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_4d/spline_4d_resource.h"

#include <godot_cpp/variant/basis.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] godot::Basis euler_deg_to_basis(const godot::Vector3 &p_deg) noexcept {
    constexpr real_t kDegToRad = static_cast<real_t>(3.14159265358979323846 / 180.0);
    return godot::Basis::from_euler(godot::Vector3(p_deg.x * kDegToRad, p_deg.y * kDegToRad, p_deg.z * kDegToRad));
}

void draw_ellipse_ring(
    IdeamGizmoDrawList &r_out,
    const godot::Vector3 &p_center,
    const godot::Basis &p_basis,
    const godot::Vector3 &p_axis_u,
    const godot::Vector3 &p_axis_v,
    real_t p_ru,
    real_t p_rv,
    int p_segments,
    GizmoSemanticRole p_role,
    uint32_t p_flags
) {
    godot::PackedVector3Array pts;
    pts.resize(p_segments);
    for (int i = 0; i < p_segments; ++i) {
        const real_t ang = static_cast<real_t>(i) * static_cast<real_t>(6.283185307179586 / p_segments);
        const godot::Vector3 local_p = p_axis_u * (std::cos(ang) * p_ru) + p_axis_v * (std::sin(ang) * p_rv);
        pts.set(i, p_center + p_basis.xform(local_p));
    }
    r_out.add_polyline(pts, true, p_role, p_flags);
}

} // namespace

bool SDFVolumeGizmo::can_handle(godot::Node3D *p_target) const {
    return godot::Object::cast_to<SDFVolumeNode3D>(p_target) != nullptr;
}

bool SDFVolumeGizmo::_is_subtract_combine(int p_combine) noexcept {
    return p_combine == SDFFieldResource::COMBINE_SUBTRACTION ||
           p_combine == SDFFieldResource::COMBINE_SMOOTH_SUBTRACTION;
}

bool SDFVolumeGizmo::_is_smooth_combine(int p_combine) noexcept {
    return p_combine == SDFFieldResource::COMBINE_SMOOTH_UNION ||
           p_combine == SDFFieldResource::COMBINE_SMOOTH_SUBTRACTION ||
           p_combine == SDFFieldResource::COMBINE_SMOOTH_INTERSECTION;
}

godot::Vector3 SDFVolumeGizmo::_get_layer_center(const godot::Dictionary &p_layer) {
    const int kind = static_cast<int>(p_layer["kind"]);
    if (kind == SDFFieldResource::LAYER_CAPSULE) {
        return (godot::Vector3(p_layer["point_a"]) + godot::Vector3(p_layer["point_b"])) * static_cast<real_t>(0.5);
    }
    return godot::Vector3(p_layer["position"]);
}

float SDFVolumeGizmo::_project_ray_onto_axis(
    const godot::Vector3 &p_ray_origin,
    const godot::Vector3 &p_ray_dir,
    const godot::Vector3 &p_anchor,
    const godot::Vector3 &p_axis
) noexcept {
    const godot::Vector3 a = p_axis.normalized();
    const godot::Vector3 w = p_ray_origin - p_anchor;
    const real_t d_dot_a   = p_ray_dir.dot(a);
    const real_t denom     = static_cast<real_t>(1.0) - d_dot_a * d_dot_a;
    if (std::abs(denom) < static_cast<real_t>(1e-5)) {
        return 0.0f;
    }
    return static_cast<float>((w.dot(a) - w.dot(p_ray_dir) * d_dot_a) / denom);
}

void SDFVolumeGizmo::_draw_layer_wireframe(
    IdeamGizmoDrawList &r_out,
    const godot::Dictionary &p_layer,
    GizmoSemanticRole p_role,
    uint32_t p_state_flags
) {
    const int kind = static_cast<int>(p_layer["kind"]);
    const godot::Vector3 pos(p_layer["position"]);
    const godot::Vector3 rot_deg(p_layer["rotation_deg"]);
    const godot::Basis basis = euler_deg_to_basis(rot_deg);
    const godot::Vector3 size(p_layer["size"]);
    const real_t radius     = std::max<real_t>(0.02, static_cast<real_t>(p_layer["radius"]));
    const real_t sec_radius = std::max<real_t>(0.0, static_cast<real_t>(p_layer["secondary_radius"]));

    switch (kind) {
        case SDFFieldResource::LAYER_SPHERE:
            r_out.add_circle(pos, basis.xform(godot::Vector3(1, 0, 0)), radius, 24, p_role, p_state_flags);
            r_out.add_circle(pos, basis.xform(godot::Vector3(0, 1, 0)), radius, 24, p_role, p_state_flags);
            r_out.add_circle(pos, basis.xform(godot::Vector3(0, 0, 1)), radius, 24, p_role, p_state_flags);
            break;
        case SDFFieldResource::LAYER_BOX:
        case SDFFieldResource::LAYER_ROUNDED_BOX:
            r_out.add_wire_box(pos, size, basis, p_role, p_state_flags);
            break;
        case SDFFieldResource::LAYER_CAPSULE: {
            const godot::Vector3 pa(p_layer["point_a"]);
            const godot::Vector3 pb(p_layer["point_b"]);
            godot::Vector3 axis = pb - pa;
            if (axis.length_squared() < 1e-6f) {
                axis = godot::Vector3(0, 1, 0);
            } else {
                axis.normalize();
            }
            const godot::Vector3 ref = (std::abs(axis.y) < 0.9f) ? godot::Vector3(0, 1, 0) : godot::Vector3(1, 0, 0);
            const godot::Vector3 u = axis.cross(ref).normalized() * radius;
            const godot::Vector3 v = axis.cross(u).normalized() * radius;
            r_out.add_circle(pa, axis, radius, 16, p_role, p_state_flags);
            r_out.add_circle(pb, axis, radius, 16, p_role, p_state_flags);
            r_out.add_segment(pa + u, pb + u, p_role, p_state_flags);
            r_out.add_segment(pa - u, pb - u, p_role, p_state_flags);
            r_out.add_segment(pa + v, pb + v, p_role, p_state_flags);
            r_out.add_segment(pa - v, pb - v, p_role, p_state_flags);
            break;
        }
        case SDFFieldResource::LAYER_CYLINDER: {
            const real_t hh = std::max<real_t>(0.02, size.y);
            const godot::Vector3 up = basis.xform(godot::Vector3(0, hh, 0));
            const godot::Vector3 n  = basis.xform(godot::Vector3(0, 1, 0));
            const godot::Vector3 u  = basis.xform(godot::Vector3(radius, 0, 0));
            const godot::Vector3 v  = basis.xform(godot::Vector3(0, 0, radius));
            r_out.add_circle(pos + up, n, radius, 20, p_role, p_state_flags);
            r_out.add_circle(pos - up, n, radius, 20, p_role, p_state_flags);
            r_out.add_segment(pos + up + u, pos - up + u, p_role, p_state_flags);
            r_out.add_segment(pos + up - u, pos - up - u, p_role, p_state_flags);
            r_out.add_segment(pos + up + v, pos - up + v, p_role, p_state_flags);
            r_out.add_segment(pos + up - v, pos - up - v, p_role, p_state_flags);
            break;
        }
        case SDFFieldResource::LAYER_TORUS: {
            const real_t minor_r = std::max<real_t>(0.02, sec_radius);
            r_out.add_circle(pos, basis.xform(godot::Vector3(0, 1, 0)), radius, 28, p_role, p_state_flags);
            for (int k = 0; k < 4; ++k) {
                const real_t ang = static_cast<real_t>(k) * static_cast<real_t>(1.5707963);
                const godot::Vector3 radial(std::cos(ang), 0, std::sin(ang));
                const godot::Vector3 tangent(-std::sin(ang), 0, std::cos(ang));
                r_out.add_circle(pos + basis.xform(radial * radius), basis.xform(tangent), minor_r, 12, p_role, p_state_flags);
            }
            break;
        }
        case SDFFieldResource::LAYER_ELLIPSOID:
            draw_ellipse_ring(r_out, pos, basis, godot::Vector3(1, 0, 0), godot::Vector3(0, 1, 0), size.x, size.y, 24, p_role, p_state_flags);
            draw_ellipse_ring(r_out, pos, basis, godot::Vector3(1, 0, 0), godot::Vector3(0, 0, 1), size.x, size.z, 24, p_role, p_state_flags);
            draw_ellipse_ring(r_out, pos, basis, godot::Vector3(0, 0, 1), godot::Vector3(0, 1, 0), size.z, size.y, 24, p_role, p_state_flags);
            break;
        case SDFFieldResource::LAYER_DOMAIN_MIRROR: {
            const godot::Vector3i axes(p_layer["mirror_axes"]);
            if (axes.x != 0) r_out.add_wire_box(pos, godot::Vector3(0.01f, 0.9f, 0.9f), basis, GIZMO_LINE_AXIS_TANGENT, p_state_flags);
            if (axes.y != 0) r_out.add_wire_box(pos, godot::Vector3(0.9f, 0.01f, 0.9f), basis, GIZMO_LINE_AXIS_TANGENT, p_state_flags);
            if (axes.z != 0) r_out.add_wire_box(pos, godot::Vector3(0.9f, 0.9f, 0.01f), basis, GIZMO_LINE_AXIS_TANGENT, p_state_flags);
            break;
        }
        case SDFFieldResource::LAYER_DOMAIN_REPEAT:
            r_out.add_wire_box(pos, size * static_cast<real_t>(0.5), basis, GIZMO_LINE_AXIS_TANGENT, p_state_flags);
            break;
        case SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE: {
            const godot::Variant src_var = p_layer.get("source_resource", godot::Variant());
            if (src_var.get_type() != godot::Variant::OBJECT) break;
            godot::Object *src_obj = static_cast<godot::Object *>(src_var);
            std::vector<godot::Vector2> prof;
            auto copy_pts = [&](const auto &raw_pts) {
                prof.reserve(raw_pts.size());
                for (const auto &v : raw_pts) {
                    prof.emplace_back(static_cast<float>(v.x), static_cast<float>(v.y));
                }
            };
            if (auto *sp2 = godot::Object::cast_to<Spline2DResource>(src_obj)) copy_pts(sp2->get_core_spline().get_smoothed_points(4));
            else if (auto *sp3 = godot::Object::cast_to<Spline3DResource>(src_obj)) copy_pts(sp3->get_core_spline().get_smoothed_points(4));
            else if (auto *sp4 = godot::Object::cast_to<Spline4DResource>(src_obj)) copy_pts(sp4->get_core_spline().get_smoothed_points(4));
            if (prof.size() < 2u) break;

            const int axis = std::clamp<int>(static_cast<int>(p_layer.get("lathe_axis", 0)), 0, 2);
            const real_t off_r = sec_radius;
            auto map_local = [&](real_t r, real_t h) -> godot::Vector3 {
                if (axis == 1) return pos + basis.xform(godot::Vector3(h, r, 0));
                if (axis == 2) return pos + basis.xform(godot::Vector3(r, 0, h));
                return pos + basis.xform(godot::Vector3(r, h, 0));
            };
            const godot::Vector3 axis_n = basis.xform(
                axis == 1 ? godot::Vector3(1, 0, 0) : (axis == 2 ? godot::Vector3(0, 0, 1) : godot::Vector3(0, 1, 0))
            );
            godot::PackedVector3Array plus_line;
            godot::PackedVector3Array minus_line;
            plus_line.resize(static_cast<int64_t>(prof.size()));
            minus_line.resize(static_cast<int64_t>(prof.size()));
            real_t min_h = prof[0].y, max_h = prof[0].y;
            for (size_t k = 0; k < prof.size(); ++k) {
                const real_t r = prof[k].x + off_r;
                const real_t h = prof[k].y;
                min_h = std::min(min_h, h);
                max_h = std::max(max_h, h);
                plus_line.set(static_cast<int64_t>(k), map_local(r, h));
                minus_line.set(static_cast<int64_t>(k), map_local(-r, h));
            }
            r_out.add_segment(map_local(0, min_h), map_local(0, max_h), GIZMO_LINE_AXIS_TANGENT, p_state_flags);
            r_out.add_polyline(plus_line, false, p_role, p_state_flags);
            r_out.add_polyline(minus_line, false, p_role, p_state_flags);
            const size_t ring_indices[3] = { 0u, prof.size() / 2u, prof.size() - 1u };
            for (size_t ri : ring_indices) {
                const real_t rr = std::abs(prof[ri].x + off_r);
                if (rr > 0.01) {
                    r_out.add_circle(map_local(0, prof[ri].y), axis_n, rr, 24, p_role, p_state_flags);
                }
            }
            break;
        }
        default:
            break;
    }
}

void SDFVolumeGizmo::build_draw_list(
    godot::Node3D *p_target,
    IdeamGizmoDrawList &r_out,
    const GizmoViewState &p_view
) const {
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(p_target);
    if (!vol) {
        return;
    }

    const godot::Ref<SDFFieldResource> field = vol->get_sdf_field();
    if (field.is_null() || (field->get_base_op_count() == 0 && field->get_delta_op_count() == 0 && field->get_layer_count() == 0)) {
        r_out.add_wire_box(godot::Vector3(), godot::Vector3(1.0f, 1.0f, 1.0f), godot::Basis(), GIZMO_LINE_CLEARANCE);
        r_out.add_label_3d(godot::Vector3(0.0f, 1.15f, 0.0f), "Empty SDF Volume — Add a shape");
        return;
    }

    // Overall volume bounds wire box
    const godot::AABB bounds = field->get_bounds_3d().grow(0.15f);
    r_out.add_wire_box(bounds.get_center(), bounds.size * static_cast<real_t>(0.5), godot::Basis(), GIZMO_LINE_CLEARANCE);

    const int sel_idx = vol->get_selected_layer_index();
    const godot::TypedArray<godot::Dictionary> layers = field->get_layers();

    for (int i = 0; i < layers.size(); ++i) {
        const godot::Dictionary layer = layers[i];
        if (!static_cast<bool>(layer["visible"])) {
            continue;
        }
        const int kind    = static_cast<int>(layer["kind"]);
        const int combine = static_cast<int>(layer["combine"]);
        const bool is_sel = (i == sel_idx);
        const bool is_sub = _is_subtract_combine(combine);

        if (is_sel) {
            _draw_layer_wireframe(
                r_out,
                layer,
                is_sub ? GIZMO_LINE_SEAM_HOLE : GIZMO_SNAP_PREVIEW,
                GIZMO_STATE_HOVER
            );

            const godot::Vector3 center = _get_layer_center(layer);
            const godot::Basis basis    = euler_deg_to_basis(godot::Vector3(layer["rotation_deg"]));
            const real_t handle_r       = static_cast<real_t>(0.055);
            const real_t arrow_len      = static_cast<real_t>(0.45);
            const auto flag_for = [&](int32_t hid) -> uint32_t {
                uint32_t f = GIZMO_STATE_NONE;
                if (p_view.hovered_handle_id == hid) f |= GIZMO_STATE_HOVER;
                if (p_view.active_handle_id == hid) f |= GIZMO_STATE_DRAGGING;
                return f;
            };

            // 3-Axis Move Arrows + Handles
            const godot::Vector3 axes[3] = {
                godot::Vector3(1, 0, 0),
                godot::Vector3(0, 1, 0),
                godot::Vector3(0, 0, 1)
            };
            const int32_t move_ids[3] = { HANDLE_MOVE_X, HANDLE_MOVE_Y, HANDLE_MOVE_Z };
            for (int a = 0; a < 3; ++a) {
                const godot::Vector3 tip = center + axes[a] * arrow_len;
                r_out.add_cone_arrow(center, axes[a], arrow_len, static_cast<real_t>(0.045), GIZMO_LINE_AXIS_NORMAL, flag_for(move_ids[a]));
                r_out.add_handle(move_ids[a], tip, GIZMO_HANDLE_SCAFFOLD, HANDLE_SHAPE_CONE, handle_r, flag_for(move_ids[a]), "Move");
            }

            // Shape-specific Dimension Handles
            const godot::Vector3 size(layer["size"]);
            const real_t radius     = std::max<real_t>(0.02, static_cast<real_t>(layer["radius"]));
            const real_t sec_radius = std::max<real_t>(0.0, static_cast<real_t>(layer["secondary_radius"]));

            if (kind == SDFFieldResource::LAYER_SPHERE) {
                r_out.add_handle(HANDLE_SIZE_X, center + basis.xform(godot::Vector3(radius, 0, 0)), GIZMO_LINE_RULER, HANDLE_SHAPE_CUBE, handle_r, flag_for(HANDLE_SIZE_X), "Radius");
            } else if (kind == SDFFieldResource::LAYER_BOX || kind == SDFFieldResource::LAYER_ROUNDED_BOX ||
                       kind == SDFFieldResource::LAYER_ELLIPSOID || kind == SDFFieldResource::LAYER_DOMAIN_REPEAT) {
                r_out.add_handle(HANDLE_SIZE_X, center + basis.xform(godot::Vector3(size.x, 0, 0)), GIZMO_LINE_RULER, HANDLE_SHAPE_CUBE, handle_r, flag_for(HANDLE_SIZE_X), "Size X");
                r_out.add_handle(HANDLE_SIZE_Y, center + basis.xform(godot::Vector3(0, size.y, 0)), GIZMO_LINE_RULER, HANDLE_SHAPE_CUBE, handle_r, flag_for(HANDLE_SIZE_Y), "Size Y");
                r_out.add_handle(HANDLE_SIZE_Z, center + basis.xform(godot::Vector3(0, 0, size.z)), GIZMO_LINE_RULER, HANDLE_SHAPE_CUBE, handle_r, flag_for(HANDLE_SIZE_Z), "Size Z");
                if (kind == SDFFieldResource::LAYER_ROUNDED_BOX) {
                    const godot::Vector3 corner = center + basis.xform(godot::Vector3(size.x, size.y, size.z));
                    r_out.add_handle(HANDLE_ROUNDING, corner, GIZMO_HANDLE_FEATURE_DETAIL, HANDLE_SHAPE_RING, handle_r * 0.85, flag_for(HANDLE_ROUNDING), "Rounding");
                }
            } else if (kind == SDFFieldResource::LAYER_CAPSULE) {
                const godot::Vector3 pa(layer["point_a"]);
                const godot::Vector3 pb(layer["point_b"]);
                r_out.add_handle(HANDLE_CAPSULE_A, pa, GIZMO_HANDLE_FEATURE_MAJOR, HANDLE_SHAPE_SPHERE, handle_r, flag_for(HANDLE_CAPSULE_A), "Point A");
                r_out.add_handle(HANDLE_CAPSULE_B, pb, GIZMO_HANDLE_FEATURE_MAJOR, HANDLE_SHAPE_SPHERE, handle_r, flag_for(HANDLE_CAPSULE_B), "Point B");
                r_out.add_handle(HANDLE_SIZE_X, center + godot::Vector3(radius, 0, 0), GIZMO_LINE_RULER, HANDLE_SHAPE_CUBE, handle_r, flag_for(HANDLE_SIZE_X), "Radius");
            } else if (kind == SDFFieldResource::LAYER_CYLINDER) {
                r_out.add_handle(HANDLE_SIZE_X, center + basis.xform(godot::Vector3(radius, 0, 0)), GIZMO_LINE_RULER, HANDLE_SHAPE_CUBE, handle_r, flag_for(HANDLE_SIZE_X), "Radius");
                r_out.add_handle(HANDLE_SIZE_Y, center + basis.xform(godot::Vector3(0, size.y, 0)), GIZMO_LINE_RULER, HANDLE_SHAPE_CUBE, handle_r, flag_for(HANDLE_SIZE_Y), "Half Height");
                r_out.add_handle(HANDLE_ROUNDING, center + basis.xform(godot::Vector3(radius, size.y, 0)), GIZMO_HANDLE_FEATURE_DETAIL, HANDLE_SHAPE_RING, handle_r * 0.85, flag_for(HANDLE_ROUNDING), "Rounding");
            } else if (kind == SDFFieldResource::LAYER_TORUS) {
                r_out.add_handle(HANDLE_SIZE_X, center + basis.xform(godot::Vector3(radius, 0, 0)), GIZMO_LINE_RULER, HANDLE_SHAPE_CUBE, handle_r, flag_for(HANDLE_SIZE_X), "Major R");
                r_out.add_handle(HANDLE_ROUNDING, center + basis.xform(godot::Vector3(radius + sec_radius, 0, 0)), GIZMO_HANDLE_FEATURE_DETAIL, HANDLE_SHAPE_RING, handle_r * 0.85, flag_for(HANDLE_ROUNDING), "Minor R");
            } else if (kind == SDFFieldResource::LAYER_UNARY_SHELL) {
                r_out.add_handle(HANDLE_ROUNDING, center + godot::Vector3(sec_radius + 0.25, 0.25, 0), GIZMO_HANDLE_FEATURE_DETAIL, HANDLE_SHAPE_RING, handle_r, flag_for(HANDLE_ROUNDING), "Shell Thickness");
            } else if (kind == SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE) {
                r_out.add_handle(HANDLE_SIZE_X, center + basis.xform(godot::Vector3(sec_radius + 0.30, 0, 0)), GIZMO_LINE_RULER, HANDLE_SHAPE_CUBE, handle_r, flag_for(HANDLE_SIZE_X), "Radial Offset");
                r_out.add_handle(HANDLE_ROUNDING, center + basis.xform(godot::Vector3(radius + 0.25, 0.25, 0)), GIZMO_HANDLE_FEATURE_DETAIL, HANDLE_SHAPE_RING, handle_r * 0.85, flag_for(HANDLE_ROUNDING), "Wall Thickness");
            }

            // Smooth blend k handle for smooth CSG combine modes
            if ((kind <= SDFFieldResource::LAYER_ELLIPSOID || kind == SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE) && _is_smooth_combine(combine)) {
                const real_t sk = static_cast<real_t>(layer["smooth_k"]);
                const godot::Vector3 sk_pos = center + godot::Vector3(-0.35 - sk, 0.35, 0.0);
                r_out.add_segment(center, sk_pos, GIZMO_HANDLE_FEATURE_DETAIL, flag_for(HANDLE_SMOOTH_K));
                r_out.add_handle(HANDLE_SMOOTH_K, sk_pos, GIZMO_HANDLE_FEATURE_DETAIL, HANDLE_SHAPE_DIAMOND, handle_r * 0.9, flag_for(HANDLE_SMOOTH_K), "Smooth k");
            }
        } else {
            // Always draw wireframe cages for subtracted ("carve") layers so negative shapes stay visible
            if (is_sub) {
                _draw_layer_wireframe(r_out, layer, GIZMO_LINE_SEAM_HOLE, GIZMO_STATE_NONE);
            }
            if (kind <= SDFFieldResource::LAYER_DOMAIN_REPEAT || kind == SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE) {
                r_out.add_handle(
                    HANDLE_LAYER_SELECT_BASE + i,
                    _get_layer_center(layer),
                    is_sub ? GIZMO_LINE_SEAM_HOLE : GIZMO_HANDLE_FEATURE_DETAIL,
                    HANDLE_SHAPE_DIAMOND,
                    static_cast<real_t>(0.045),
                    GIZMO_STATE_NONE,
                    godot::String(layer["name"]),
                    true
                );
            }
        }
    }

    // Slice diagnostic plane frame + offset handle
    if (vol->is_slice_preview_enabled()) {
        const godot::Vector3 bc = bounds.get_center();
        const godot::Vector3 hs = bounds.size * static_cast<real_t>(0.55);
        const int axis = vol->get_slice_axis();
        const real_t off = vol->get_slice_offset();
        godot::Vector3 frame_c = bc;
        godot::Vector3 frame_h = hs;
        godot::Vector3 handle_p = bc;
        if (axis == SDFVolumeNode3D::SLICE_AXIS_X) {
            frame_c.x = off; frame_h.x = 0.01f; handle_p = godot::Vector3(off, bc.y, bc.z + hs.z * 0.7f);
        } else if (axis == SDFVolumeNode3D::SLICE_AXIS_Z) {
            frame_c.z = off; frame_h.z = 0.01f; handle_p = godot::Vector3(bc.x + hs.x * 0.7f, bc.y, off);
        } else {
            frame_c.y = off; frame_h.y = 0.01f; handle_p = godot::Vector3(bc.x + hs.x * 0.7f, off, bc.z);
        }
        r_out.add_wire_box(frame_c, frame_h, godot::Basis(), GIZMO_SNAP_PREVIEW);
        r_out.add_handle(HANDLE_SLICE_OFFSET, handle_p, GIZMO_SNAP_PREVIEW, HANDLE_SHAPE_DISC, static_cast<real_t>(0.07), GIZMO_STATE_NONE, "Slice Offset");
    }
}

godot::String SDFVolumeGizmo::get_handle_name(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_secondary;
    if (p_handle_id >= HANDLE_LAYER_SELECT_BASE) {
        if (auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(p_target)) {
            if (auto f = vol->get_sdf_field(); f.is_valid()) {
                const godot::Dictionary d = f->get_layer(p_handle_id - HANDLE_LAYER_SELECT_BASE);
                if (d.has("name")) return godot::String(d["name"]);
            }
        }
        return "Select Layer";
    }
    switch (p_handle_id) {
        case HANDLE_MOVE_X:       return "Move X";
        case HANDLE_MOVE_Y:       return "Move Y";
        case HANDLE_MOVE_Z:       return "Move Z";
        case HANDLE_SIZE_X:       return "Size / Radius X";
        case HANDLE_SIZE_Y:       return "Size / Height Y";
        case HANDLE_SIZE_Z:       return "Size Z";
        case HANDLE_CAPSULE_A:    return "Capsule Point A";
        case HANDLE_CAPSULE_B:    return "Capsule Point B";
        case HANDLE_SMOOTH_K:     return "Smooth Blend k";
        case HANDLE_ROUNDING:     return "Rounding / Thickness";
        case HANDLE_SLICE_OFFSET: return "Slice Offset";
        default:                  return "SDF Handle";
    }
}

godot::Variant SDFVolumeGizmo::get_handle_value(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_secondary;
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(p_target);
    if (!vol) return godot::Variant();
    if (p_handle_id == HANDLE_SLICE_OFFSET) {
        return vol->get_slice_offset();
    }
    if (auto f = vol->get_sdf_field(); f.is_valid()) {
        return f->get_layers();
    }
    return godot::Variant();
}

void SDFVolumeGizmo::on_handle_drag_begin(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray
) {
    (void)p_ray;
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(p_target);
    if (!vol) return;
    DragSnapshot snap;
    snap.handle_id           = p_handle_id;
    snap.layer_idx           = vol->get_selected_layer_index();
    snap.slice_offset_before = vol->get_slice_offset();
    if (auto f = vol->get_sdf_field(); f.is_valid()) {
        snap.layers_before = f->get_layers();
        if (p_handle_id != HANDLE_SLICE_OFFSET && p_handle_id < HANDLE_LAYER_SELECT_BASE) {
            f->begin_undo_transaction("Transform SDF Layer");
        }
    }
    drag_snapshots_[vol->get_instance_id()] = snap;
}

void SDFVolumeGizmo::on_handle_drag_update(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray,
    godot::BitField<godot::KeyModifierMask> p_modifiers
) {
    (void)p_modifiers;
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(p_target);
    if (!vol || !p_ray.is_valid()) return;
    if (p_handle_id >= HANDLE_LAYER_SELECT_BASE) {
        return;
    }

    const uint64_t nid = vol->get_instance_id();
    if (!drag_snapshots_.has(nid)) {
        on_handle_drag_begin(p_target, p_handle_id, p_ray);
    }

    const godot::Transform3D inv_gt = vol->get_global_transform().affine_inverse();
    const godot::Vector3 ray_from   = inv_gt.xform(p_ray.origin);
    const godot::Vector3 ray_dir    = inv_gt.basis.xform(p_ray.normal).normalized();

    if (p_handle_id == HANDLE_SLICE_OFFSET) {
        const int axis = vol->get_slice_axis();
        const godot::Vector3 a = (axis == SDFVolumeNode3D::SLICE_AXIS_X)
            ? godot::Vector3(1, 0, 0)
            : ((axis == SDFVolumeNode3D::SLICE_AXIS_Z) ? godot::Vector3(0, 0, 1) : godot::Vector3(0, 1, 0));
        const float off = _project_ray_onto_axis(ray_from, ray_dir, godot::Vector3(), a);
        vol->set_slice_offset(std::clamp(off, -10.0f, 10.0f));
        vol->update_gizmos();
        return;
    }

    godot::Ref<SDFFieldResource> field = vol->get_sdf_field();
    const int sel_idx = vol->get_selected_layer_index();
    if (field.is_null() || sel_idx < 0 || sel_idx >= field->get_layer_count()) {
        return;
    }

    godot::Dictionary layer = field->get_layer(sel_idx);
    const int kind = static_cast<int>(layer["kind"]);
    const godot::Vector3 center = _get_layer_center(layer);
    const godot::Basis basis    = euler_deg_to_basis(godot::Vector3(layer["rotation_deg"]));
    const real_t arrow_len      = static_cast<real_t>(0.45);

    if (p_handle_id == HANDLE_MOVE_X || p_handle_id == HANDLE_MOVE_Y || p_handle_id == HANDLE_MOVE_Z) {
        const godot::Vector3 axis = (p_handle_id == HANDLE_MOVE_X)
            ? godot::Vector3(1, 0, 0)
            : ((p_handle_id == HANDLE_MOVE_Y) ? godot::Vector3(0, 1, 0) : godot::Vector3(0, 0, 1));
        const float s = _project_ray_onto_axis(ray_from, ray_dir, godot::Vector3(), axis);
        const float new_coord = s - static_cast<float>(arrow_len);
        if (kind == SDFFieldResource::LAYER_CAPSULE) {
            godot::Vector3 pa(layer["point_a"]);
            godot::Vector3 pb(layer["point_b"]);
            const godot::Vector3 delta = axis * (new_coord - (p_handle_id == HANDLE_MOVE_X ? center.x : (p_handle_id == HANDLE_MOVE_Y ? center.y : center.z)));
            layer["point_a"]  = pa + delta;
            layer["point_b"]  = pb + delta;
            layer["position"] = (pa + pb) * static_cast<real_t>(0.5) + delta;
        } else {
            godot::Vector3 pos(layer["position"]);
            if (p_handle_id == HANDLE_MOVE_X) pos.x = new_coord;
            else if (p_handle_id == HANDLE_MOVE_Y) pos.y = new_coord;
            else pos.z = new_coord;
            layer["position"] = pos;
        }
    } else if (p_handle_id == HANDLE_SIZE_X || p_handle_id == HANDLE_SIZE_Y || p_handle_id == HANDLE_SIZE_Z) {
        const godot::Vector3 local_axis = (p_handle_id == HANDLE_SIZE_X)
            ? godot::Vector3(1, 0, 0)
            : ((p_handle_id == HANDLE_SIZE_Y) ? godot::Vector3(0, 1, 0) : godot::Vector3(0, 0, 1));
        const float s = std::max(0.02f, _project_ray_onto_axis(ray_from, ray_dir, center, basis.xform(local_axis)));
        if (kind == SDFFieldResource::LAYER_SPHERE || kind == SDFFieldResource::LAYER_CAPSULE ||
            kind == SDFFieldResource::LAYER_TORUS || (kind == SDFFieldResource::LAYER_CYLINDER && p_handle_id == HANDLE_SIZE_X)) {
            layer["radius"] = std::clamp(s, 0.02f, 10.0f);
        } else if (kind == SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE && p_handle_id == HANDLE_SIZE_X) {
            layer["secondary_radius"] = std::clamp(s - 0.30f, 0.0f, 4.0f);
        } else {
            godot::Vector3 sz(layer["size"]);
            if (p_handle_id == HANDLE_SIZE_X) sz.x = std::clamp(s, 0.02f, 10.0f);
            else if (p_handle_id == HANDLE_SIZE_Y) sz.y = std::clamp(s, 0.02f, 10.0f);
            else sz.z = std::clamp(s, 0.02f, 10.0f);
            layer["size"] = sz;
        }
    } else if (p_handle_id == HANDLE_CAPSULE_A || p_handle_id == HANDLE_CAPSULE_B) {
        const godot::Vector3 anchor = (p_handle_id == HANDLE_CAPSULE_A) ? godot::Vector3(layer["point_a"]) : godot::Vector3(layer["point_b"]);
        const float t = std::max(0.0f, static_cast<float>((anchor - ray_from).dot(ray_dir)));
        const godot::Vector3 new_pt = ray_from + ray_dir * t;
        if (p_handle_id == HANDLE_CAPSULE_A) layer["point_a"] = new_pt;
        else layer["point_b"] = new_pt;
        layer["position"] = (godot::Vector3(layer["point_a"]) + godot::Vector3(layer["point_b"])) * static_cast<real_t>(0.5);
    } else if (p_handle_id == HANDLE_SMOOTH_K) {
        const float s = _project_ray_onto_axis(ray_from, ray_dir, center + godot::Vector3(-0.35f, 0.35f, 0.0f), godot::Vector3(-1, 0, 0));
        layer["smooth_k"] = std::clamp(s, 0.0f, 1.0f);
    } else if (p_handle_id == HANDLE_ROUNDING) {
        if (kind == SDFFieldResource::LAYER_TORUS) {
            const float maj = static_cast<float>(layer["radius"]);
            const float s = _project_ray_onto_axis(ray_from, ray_dir, center + basis.xform(godot::Vector3(maj, 0, 0)), basis.xform(godot::Vector3(1, 0, 0)));
            layer["secondary_radius"] = std::clamp(s, 0.01f, 2.0f);
        } else if (kind == SDFFieldResource::LAYER_UNARY_SHELL) {
            const float s = _project_ray_onto_axis(ray_from, ray_dir, center + godot::Vector3(0.25f, 0.25f, 0.0f), godot::Vector3(1, 0, 0));
            layer["secondary_radius"] = std::clamp(s, 0.005f, 1.0f);
        } else if (kind == SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE) {
            const float s = _project_ray_onto_axis(ray_from, ray_dir, center + basis.xform(godot::Vector3(0.25f, 0.25f, 0.0f)), basis.xform(godot::Vector3(1, 0, 0)));
            layer["radius"] = std::clamp(s, 0.01f, 0.5f);
        } else {
            const godot::Vector3 sz(layer["size"]);
            const float s = _project_ray_onto_axis(ray_from, ray_dir, center + basis.xform(sz), basis.xform(godot::Vector3(1, 1, 1)));
            layer["secondary_radius"] = std::clamp(0.2f - s * 0.5f, 0.0f, std::min({static_cast<float>(sz.x), static_cast<float>(sz.y), static_cast<float>(sz.z)}));
        }
    }

    field->update_layer(sel_idx, layer);
    vol->update_gizmos();
}

void SDFVolumeGizmo::on_handle_drag_commit(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_cancel
) {
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(p_target);
    if (!vol) return;
    const uint64_t nid = vol->get_instance_id();
    if (!drag_snapshots_.has(nid)) return;
    const DragSnapshot snap = drag_snapshots_[nid];
    drag_snapshots_.erase(nid);

    if (p_handle_id == HANDLE_SLICE_OFFSET) {
        if (p_cancel) {
            vol->set_slice_offset(snap.slice_offset_before);
            vol->update_gizmos();
            return;
        }
        const float cur = vol->get_slice_offset();
        if (auto ur = resolve_undo_redo(); ur.is_valid()) {
            ur->create_action("Adjust SDF Slice Offset", godot::UndoRedo::MERGE_DISABLE, nullptr);
            ur->add_do_method(vol, "set_slice_offset", cur);
            ur->add_undo_method(vol, "set_slice_offset", snap.slice_offset_before);
            ur->commit_action(false);
        }
        return;
    }

    godot::Ref<SDFFieldResource> field = vol->get_sdf_field();
    if (field.is_null()) return;
    if (p_cancel) {
        field->cancel_undo_transaction();
    } else {
        field->commit_undo_transaction();
    }
    vol->update_gizmos();
}

bool SDFVolumeGizmo::on_handle_clicked(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    godot::BitField<godot::KeyModifierMask> p_modifiers
) {
    (void)p_modifiers;
    if (p_handle_id >= HANDLE_LAYER_SELECT_BASE) {
        if (auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(p_target)) {
            vol->set_selected_layer_index(p_handle_id - HANDLE_LAYER_SELECT_BASE);
            request_redraw();
            return true;
        }
    }
    return false;
}

} // namespace ideam::godot_ext
