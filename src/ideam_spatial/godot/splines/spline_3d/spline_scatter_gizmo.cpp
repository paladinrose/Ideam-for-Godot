#include "godot/splines/spline_3d/spline_scatter_gizmo.h"

#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_3d/spline_handle_kit.h"
#include "godot/splines/spline_3d/spline_multi_mesh_3d.h"

#include <godot_cpp/classes/undo_redo.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>

namespace ideam::godot_ext {

bool SplineScatterGizmo::can_handle(godot::Node3D *p_target) const {
    return p_target != nullptr && godot::Object::cast_to<SplineMultiMesh3D>(p_target) != nullptr;
}

godot::String SplineScatterGizmo::get_gizmo_name() const {
    return "SplineScatterGizmo";
}

int32_t SplineScatterGizmo::get_priority() const {
    return 10;
}

void SplineScatterGizmo::build_draw_list(
    godot::Node3D *p_target,
    IdeamGizmoDrawList &r_out,
    const GizmoViewState &p_view
) const {
    using namespace godot;
    (void)p_view;
    auto *node = Object::cast_to<SplineMultiMesh3D>(p_target);
    if (!node) return;

    const Ref<Spline3DResource> s3 = node->get_path_spline_3d();
    if (s3.is_valid() && s3->get_point_count() >= 2) {
        const PackedVector3Array smoothed = s3->get_smoothed_points(10);
        r_out.add_polyline(smoothed, false, GIZMO_PLUMB_BALANCED);

        const float hw = static_cast<float>(node->get_scatter_width() * 0.5);
        if (hw > 0.01f) {
            PackedVector3Array rails;
            const TypedArray<Transform3D> frames = s3->compute_bishop_transforms(6);
            for (int64_t i = 0; i + 1 < frames.size(); ++i) {
                const Transform3D f0 = frames[i];
                const Transform3D f1 = frames[i + 1];
                const Vector3 r0 = f0.basis.get_column(0) * hw;
                const Vector3 r1 = f1.basis.get_column(0) * hw;
                rails.push_back(f0.origin - r0);
                rails.push_back(f1.origin - r1);
                rails.push_back(f0.origin + r0);
                rails.push_back(f1.origin + r1);
            }
            if (!rails.is_empty()) r_out.add_lines(rails, GIZMO_LINE_CLEARANCE);
        }

        for (int i = 0; i < s3->get_point_count(); ++i) {
            r_out.add_handle(
                HANDLE_ANCHOR_BASE + i,
                s3->get_point_position(i),
                GIZMO_HANDLE_SPLINE_ANCHOR,
                HANDLE_SHAPE_SPHERE,
                static_cast<real_t>(0.05),
                GIZMO_STATE_NONE,
                String("Scatter Path Point ") + String::num_int64(i)
            );
        }
        const Transform3D xf0 = s3->get_transform_at_percent(0.0f);
        r_out.add_handle(
            HANDLE_SCATTER_WIDTH,
            xf0.origin + xf0.basis.get_column(0) * std::max(0.25f, hw),
            GIZMO_LINE_RULER,
            HANDLE_SHAPE_DIAMOND,
            static_cast<real_t>(0.05),
            GIZMO_STATE_NONE,
            "Scatter Ribbon Width"
        );
    }
}

godot::String SplineScatterGizmo::get_handle_name(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_target;
    (void)p_secondary;
    if (p_handle_id == HANDLE_SCATTER_WIDTH) return "Scatter Ribbon Width";
    return godot::String("Scatter Path Point ") + godot::String::num_int64(p_handle_id);
}

godot::Variant SplineScatterGizmo::get_handle_value(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_secondary
) const {
    (void)p_secondary;
    auto *node = godot::Object::cast_to<SplineMultiMesh3D>(p_target);
    if (!node) return godot::Variant();
    if (p_handle_id == HANDLE_SCATTER_WIDTH) return node->get_scatter_width();
    if (node->get_path_spline_3d().is_valid() && p_handle_id >= 0 && p_handle_id < node->get_path_spline_3d()->get_point_count()) {
        return node->get_path_spline_3d()->get_point_position(p_handle_id);
    }
    return godot::Variant();
}

void SplineScatterGizmo::on_handle_drag_begin(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray
) {
    (void)p_ray;
    if (!p_target) return;
    drag_restore_[p_target->get_instance_id()] = get_handle_value(p_target, p_handle_id, false);
}

void SplineScatterGizmo::on_handle_drag_update(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    const GizmoRay &p_ray,
    godot::BitField<godot::KeyModifierMask> p_modifiers
) {
    using namespace godot;
    (void)p_modifiers;
    auto *node = Object::cast_to<SplineMultiMesh3D>(p_target);
    if (!node || node->get_path_spline_3d().is_null() || !p_ray.is_valid()) return;

    if (!drag_restore_.has(node->get_instance_id())) {
        on_handle_drag_begin(p_target, p_handle_id, p_ray);
    }

    const Transform3D inv_gxf = node->get_global_transform().affine_inverse();
    const Vector3 ray_from    = inv_gxf.xform(p_ray.origin);
    const Vector3 ray_dir     = inv_gxf.basis.xform(p_ray.normal).normalized();

    if (p_handle_id == HANDLE_SCATTER_WIDTH) {
        const Vector3 p0  = node->get_path_spline_3d()->get_point_position(0);
        const Vector3 hit = ray_from + ray_dir * std::max(0.1f, (p0 - ray_from).dot(ray_dir));
        node->set_scatter_width(hit.distance_to(p0) * 2.0f);
        node->update_gizmos();
        return;
    }

    if (p_handle_id >= 0 && p_handle_id < node->get_path_spline_3d()->get_point_count()) {
        const Vector3 cur = node->get_path_spline_3d()->get_point_position(p_handle_id);
        const float dist  = std::max(0.1f, (cur - ray_from).dot(ray_dir));
        node->get_path_spline_3d()->set_point_position(p_handle_id, ray_from + ray_dir * dist);
        node->update_gizmos();
    }
}

void SplineScatterGizmo::on_handle_drag_commit(
    godot::Node3D *p_target,
    int32_t p_handle_id,
    bool p_cancel
) {
    using namespace godot;
    auto *node = Object::cast_to<SplineMultiMesh3D>(p_target);
    if (!node) return;
    const uint64_t nid = node->get_instance_id();
    if (!drag_restore_.has(nid)) return;
    const Variant restore = drag_restore_[nid];
    drag_restore_.erase(nid);

    if (p_handle_id == HANDLE_SCATTER_WIDTH) {
        if (p_cancel) {
            node->set_scatter_width(restore);
            return;
        }
        const Ref<IdeamUndoRedo> ur = SplineHandleKit::resolve_fallback_undo_redo(resolve_undo_redo());
        if (ur.is_valid()) {
            ur->create_action("Adjust Scatter Ribbon Width", UndoRedo::MERGE_DISABLE, node);
            ur->add_do_method(Callable(node, "set_scatter_width").bind(node->get_scatter_width()));
            ur->add_undo_method(Callable(node, "set_scatter_width").bind(restore));
            ur->commit_action(false);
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
