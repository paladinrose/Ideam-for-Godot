#include "godot/splines/spline_3d/spline_extrude_gizmo.h"

#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_3d/spline_extrude_mesh_3d.h"
#include "godot/splines/spline_3d/spline_handle_kit.h"
#include "godot/splines/spline_4d/spline_4d_resource.h"

#include <godot_cpp/classes/undo_redo.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

bool SplineExtrudeGizmo::can_handle(godot::Node3D *p_target) const {
    return p_target != nullptr && godot::Object::cast_to<SplineExtrudeMesh3D>(p_target) != nullptr;
}

godot::String SplineExtrudeGizmo::get_gizmo_name() const {
    return "SplineExtrudeGizmo";
}

int32_t SplineExtrudeGizmo::get_priority() const {
    return 10;
}

void SplineExtrudeGizmo::build_draw_list(
    godot::Node3D *p_target,
    IdeamGizmoDrawList &r_out,
    const GizmoViewState &p_view
) const {
    using namespace godot;
    (void)p_view;
    auto *node = Object::cast_to<SplineExtrudeMesh3D>(p_target);
    if (!node) return;

    const Ref<Spline4DResource> s4 = node->get_path_spline_4d();
    const Ref<Spline3DResource> s3 = node->get_path_spline_3d();
    const bool use_4d = s4.is_valid() && s4->get_point_count() >= 2;
    const bool use_3d = !use_4d && s3.is_valid() && s3->get_point_count() >= 2;
    if (!use_4d && !use_3d) return;

    PackedVector3Array lines;
    const TypedArray<Transform3D> frames = use_4d
        ? s4->compute_bishop_transforms_3d(6)
        : s3->compute_bishop_transforms(6);

    for (int64_t i = 0; i < frames.size(); ++i) {
        const Transform3D xf = frames[i];
        if (i + 1 < frames.size()) {
            const Transform3D next_xf = frames[i + 1];
            lines.push_back(xf.origin);
            lines.push_back(next_xf.origin);
        }
        if (i % 2 == 0) {
            constexpr int RING_SEG = 16;
            const Vector2 sc = node->get_profile_scale();
            for (int k = 0; k < RING_SEG; ++k) {
                const float a0 = (static_cast<float>(k) / static_cast<float>(RING_SEG)) * 6.283185307179586f;
                const float a1 = (static_cast<float>(k + 1) / static_cast<float>(RING_SEG)) * 6.283185307179586f;
                lines.push_back(xf.xform(Vector3(std::cos(a0) * sc.x, std::sin(a0) * sc.y, 0.0f)));
                lines.push_back(xf.xform(Vector3(std::cos(a1) * sc.x, std::sin(a1) * sc.y, 0.0f)));
            }
        }
    }
    if (!lines.is_empty()) {
        r_out.add_lines(lines, GIZMO_LINE_AXIS_NORMAL);
    }

    const int n_pts = use_4d ? s4->get_point_count() : s3->get_point_count();
    for (int i = 0; i < n_pts; ++i) {
        r_out.add_handle(
            HANDLE_ANCHOR_BASE + i,
            use_4d ? s4->get_point_position_3d(i) : s3->get_point_position(i),
            GIZMO_HANDLE_SPLINE_ANCHOR,
            HANDLE_SHAPE_SPHERE,
            static_cast<real_t>(0.05),
            GIZMO_STATE_NONE,
            String("Extrude Path Point ") + String::num_int64(i)
        );
    }
    if (!frames.is_empty()) {
        const Transform3D start_xf = frames[0];
        r_out.add_handle(
            HANDLE_PROFILE_RADIUS,
            start_xf.xform(Vector3(node->get_profile_scale().x, 0.0f, 0.0f)),
            GIZMO_LINE_RULER,
            HANDLE_SHAPE_RING,
            static_cast<real_t>(0.05),
            GIZMO_STATE_NONE,
            "Extrude Profile Scale"
        );
    }
}

godot::String SplineExtrudeGizmo::get_handle_name(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_target;
    (void)p_secondary;
    if (p_handle_id == HANDLE_PROFILE_RADIUS) return "Extrude Profile Scale";
    if (p_handle_id == HANDLE_TOTAL_TWIST) return "Extrude Total Twist";
    return godot::String("Extrude Path Point ") + godot::String::num_int64(p_handle_id);
}

godot::Variant SplineExtrudeGizmo::get_handle_value(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_secondary;
    auto *node = godot::Object::cast_to<SplineExtrudeMesh3D>(p_target);
    if (!node) return godot::Variant();
    if (p_handle_id == HANDLE_PROFILE_RADIUS) return node->get_profile_scale();
    if (node->get_path_spline_4d().is_valid() && p_handle_id >= 0 && p_handle_id < node->get_path_spline_4d()->get_point_count()) {
        return node->get_path_spline_4d()->get_point_position_3d(p_handle_id);
    }
    if (node->get_path_spline_3d().is_valid() && p_handle_id >= 0 && p_handle_id < node->get_path_spline_3d()->get_point_count()) {
        return node->get_path_spline_3d()->get_point_position(p_handle_id);
    }
    return godot::Variant();
}

void SplineExtrudeGizmo::on_handle_drag_begin(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray
) {
    (void)p_ray;
    if (!p_target) return;
    ExtrudeDragState st{};
    st.initial_value = get_handle_value(p_target, p_handle_id, false);
    st.active = true;
    active_drags_[p_target->get_instance_id()] = st;
}

void SplineExtrudeGizmo::on_handle_drag_update(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray,
    godot::BitField<godot::KeyModifierMask> p_modifiers
) {
    using namespace godot;
    (void)p_modifiers;
    auto *node = Object::cast_to<SplineExtrudeMesh3D>(p_target);
    if (!node || !p_ray.is_valid()) return;

    if (!active_drags_.has(node->get_instance_id())) {
        on_handle_drag_begin(p_target, p_handle_id, p_ray);
    }

    const Transform3D inv_gxf = node->get_global_transform().affine_inverse();
    const Vector3 ray_from    = inv_gxf.xform(p_ray.origin);
    const Vector3 ray_dir     = inv_gxf.basis.xform(p_ray.normal).normalized();

    if (p_handle_id == HANDLE_PROFILE_RADIUS) {
        const Vector3 origin = (node->get_path_spline_3d().is_valid() && node->get_path_spline_3d()->get_point_count() > 0)
            ? node->get_path_spline_3d()->get_point_position(0)
            : Vector3();
        const Vector3 hit = ray_from + ray_dir * std::max(0.1f, (origin - ray_from).length());
        const float r     = std::max(0.02f, hit.distance_to(origin));
        node->set_profile_scale(Vector2(r, r));
        node->update_gizmos();
        return;
    }

    if (node->get_path_spline_4d().is_valid() && p_handle_id >= 0 && p_handle_id < node->get_path_spline_4d()->get_point_count()) {
        const Vector3 cur = node->get_path_spline_4d()->get_point_position_3d(p_handle_id);
        const float dist  = std::max(0.1f, (cur - ray_from).dot(ray_dir));
        node->get_path_spline_4d()->set_point_position_3d(p_handle_id, ray_from + ray_dir * dist);
    } else if (node->get_path_spline_3d().is_valid() && p_handle_id >= 0 && p_handle_id < node->get_path_spline_3d()->get_point_count()) {
        const Vector3 cur = node->get_path_spline_3d()->get_point_position(p_handle_id);
        const float dist  = std::max(0.1f, (cur - ray_from).dot(ray_dir));
        node->get_path_spline_3d()->set_point_position(p_handle_id, ray_from + ray_dir * dist);
    }
    node->update_gizmos();
}

void SplineExtrudeGizmo::on_handle_drag_commit(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_cancel
) {
    using namespace godot;
    auto *node = Object::cast_to<SplineExtrudeMesh3D>(p_target);
    if (!node) return;
    const uint64_t nid = node->get_instance_id();
    if (!active_drags_.has(nid)) return;
    const Variant restore = active_drags_[nid].initial_value;
    active_drags_.erase(nid);

    if (p_handle_id == HANDLE_PROFILE_RADIUS) {
        if (p_cancel) {
            node->set_profile_scale(restore);
            return;
        }
        const Ref<IdeamUndoRedo> ur = SplineHandleKit::resolve_fallback_undo_redo(resolve_undo_redo());
        if (ur.is_valid()) {
            ur->create_action("Scale Extrude Profile", UndoRedo::MERGE_DISABLE, node);
            ur->add_do_method(Callable(node, "set_profile_scale").bind(node->get_profile_scale()));
            ur->add_undo_method(Callable(node, "set_profile_scale").bind(restore));
            ur->commit_action(false);
        }
        return;
    }

    if (node->get_path_spline_4d().is_valid() && p_handle_id >= 0 && p_handle_id < node->get_path_spline_4d()->get_point_count()) {
        const auto s4 = node->get_path_spline_4d();
        const Vector4 final_pos = s4->get_point_position(p_handle_id);
        const Vector3 restore3 = restore;
        const Vector4 restore4(restore3.x, restore3.y, restore3.z, final_pos.w);
        s4->set_point_position(p_handle_id, restore4);
        if (!p_cancel) {
            s4->commit_set_point_position(p_handle_id, final_pos);
        }
        return;
    }

    if (node->get_path_spline_3d().is_valid() && p_handle_id >= 0 && p_handle_id < node->get_path_spline_3d()->get_point_count()) {
        const Vector3 final_pos = node->get_path_spline_3d()->get_point_position(p_handle_id);
        node->get_path_spline_3d()->set_point_position(p_handle_id, restore);
        if (!p_cancel) {
            node->get_path_spline_3d()->commit_set_point_position(p_handle_id, final_pos);
        }
    }
}

} // namespace ideam::godot_ext
