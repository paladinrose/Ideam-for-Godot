#pragma once

/**
 * @file spline_corridor_gizmo.h
 * @brief Trans-environment `IdeamGizmo` for `SplineZone3D`.
 *
 * Renders 3D corridor capture rings, envelope rails, and interactive radius and path
 * anchor manipulation handles.
 */

#include "export.h"
#include "godot/gizmos/ideam_gizmo.h"

#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Interactive 3D gizmo controller for `SplineZone3D`.
 */
class IDEAM_SPATIAL_API SplineCorridorGizmo : public IdeamGizmo {
    GDCLASS(SplineCorridorGizmo, IdeamGizmo)

public:
    static constexpr int32_t HANDLE_ANCHOR_BASE     = 0;
    static constexpr int32_t HANDLE_CORRIDOR_RADIUS = 50000;

private:
    mutable godot::HashMap<uint64_t, godot::Variant> drag_restore_;

protected:
    static void _bind_methods() {}

public:
    SplineCorridorGizmo() = default;
    ~SplineCorridorGizmo() override = default;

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
