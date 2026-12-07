#pragma once

#include "export.h"

/**
 * spline_3d_gizmo.h
 * Trans-Environment `IdeamGizmo` for `SplineNode3D` (`src/godot/splines/spline_3d/`).
 *
 * Delegates curve, anchor, tangent, section-split, Bishop-frame, and AABB cage
 * rendering & manipulation to `SplineHandleKit`, keeping all existing handle IDs
 * (`0..N-1`, `10000+`, `20000+`, `30000+`, `40000..40001`) 100% compatible while
 * adding `SplineNode3D`'s live playback-pose diamond overlay.
 */

#include "godot/gizmos/ideam_gizmo.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_3d/spline_handle_kit.h"
#include "godot/splines/spline_3d/spline_node3d.h"

#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace ideam::godot_ext {

class IDEAM_SPATIAL_API Spline3DGizmo : public IdeamGizmo {
    GDCLASS(Spline3DGizmo, IdeamGizmo)

public:
    static constexpr int32_t HANDLE_ANCHOR_BASE          = SplineHandleKit::HANDLE_ANCHOR_OFFSET;
    static constexpr int32_t HANDLE_BACK_OFFSET          = SplineHandleKit::HANDLE_BACK_OFFSET;
    static constexpr int32_t HANDLE_FORE_OFFSET          = SplineHandleKit::HANDLE_FORE_OFFSET;
    static constexpr int32_t HANDLE_SECTION_SPLIT_OFFSET = SplineHandleKit::HANDLE_SECTION_SPLIT_OFFSET;
    static constexpr int32_t HANDLE_AABB_SCALE_ID        = SplineHandleKit::HANDLE_AABB_SCALE_OFFSET;
    static constexpr int32_t HANDLE_AABB_ROTATE_Y_ID     = SplineHandleKit::HANDLE_AABB_ROTATE_Y_OFFSET;

private:
    mutable godot::HashMap<uint64_t, SplineHandleDragState> active_drags_;

protected:
    static void _bind_methods();

public:
    Spline3DGizmo() = default;
    ~Spline3DGizmo() override = default;

    [[nodiscard]] bool can_handle(godot::Node3D *p_target) const override;
    [[nodiscard]] godot::String get_gizmo_name() const override;
    [[nodiscard]] int32_t get_priority() const override;

    void build_draw_list(
        godot::Node3D *p_target,
        IdeamGizmoDrawList &r_out,
        const GizmoViewState &p_view
    ) const override;

    [[nodiscard]] godot::String get_handle_name(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        bool p_secondary
    ) const override;

    [[nodiscard]] godot::Variant get_handle_value(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        bool p_secondary
    ) const override;

    void on_handle_drag_begin(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        const GizmoRay &p_ray
    ) override;

    void on_handle_drag_update(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        const GizmoRay &p_ray,
        godot::BitField<godot::KeyModifierMask> p_modifiers
    ) override;

    void on_handle_drag_commit(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        bool p_cancel
    ) override;
};

} // namespace ideam::godot_ext
