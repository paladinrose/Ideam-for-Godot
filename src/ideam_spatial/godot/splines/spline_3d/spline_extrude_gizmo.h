#pragma once

/**
 * @file spline_extrude_gizmo.h
 * @brief Trans-environment `IdeamGizmo` for `SplineExtrudeMesh3D`.
 *
 * Renders swept cross-section rings along the extrusion path and exposes anchor and
 * profile-radius manipulation handles.
 */

#include "export.h"
#include "godot/gizmos/ideam_gizmo.h"

#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Interactive 3D gizmo controller for `SplineExtrudeMesh3D`.
 */
class IDEAM_SPATIAL_API SplineExtrudeGizmo : public IdeamGizmo {
    GDCLASS(SplineExtrudeGizmo, IdeamGizmo)

public:
    static constexpr int32_t HANDLE_ANCHOR_BASE    = 0;
    static constexpr int32_t HANDLE_PROFILE_RADIUS = 50000;
    static constexpr int32_t HANDLE_TOTAL_TWIST    = 50001;

private:
    struct ExtrudeDragState {
        godot::Variant initial_value;
        bool active = false;
    };

    mutable godot::HashMap<uint64_t, ExtrudeDragState> active_drags_;

protected:
    static void _bind_methods() {}

public:
    SplineExtrudeGizmo() = default;
    ~SplineExtrudeGizmo() override = default;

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
