#pragma once

#include "export.h"

/**
 * spline_cage_gizmo.h
 * Trans-Environment `IdeamGizmo` for `SplineCageNode3D` (`src/godot/splines/spline_3d/`).
 *
 * Uses `SplineHandleKit` to render and interactively sculpt every meridian and latitude
 * spline in a `SplineCageVolumeResource` across all 4 `IdeamGizmo` execution contexts:
 *   - Meridian splines occupy slots `0 .. M-1`; latitude ribs occupy slots `M .. M+L-1`,
 *     spaced by `SplineHandleKit::HANDLE_BLOCK_STRIDE` (`100000`).
 *   - Shared poles and meridian-rib intersections are deduplicated via `anchor_filter`
 *     (`SplineCageVolumeResource::is_canonical_slot_point`).
 *   - Dragging any control point immediately invokes `propagate_slot_point_edit(...)`
 *     so pinned junctions and bilateral symmetry mirrors update live.
 *   - Commits a single atomic multi-spline snapshot onto `IdeamUndoRedo`.
 */

#include "godot/gizmos/ideam_gizmo.h"
#include "godot/splines/spline_3d/spline_cage_node_3d.h"
#include "godot/splines/spline_3d/spline_handle_kit.h"

#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace ideam::godot_ext {

class IDEAM_SPATIAL_API SplineCageGizmo : public IdeamGizmo {
    GDCLASS(SplineCageGizmo, IdeamGizmo)

private:
    struct CageDragState {
        int32_t slot_index = -1;
        godot::Dictionary initial_cage_snapshot;
        SplineHandleDragState spline_state;
        bool active = false;
    };

    mutable godot::HashMap<uint64_t, CageDragState> active_drags_;

protected:
    static void _bind_methods();

public:
    SplineCageGizmo() = default;
    ~SplineCageGizmo() override = default;

    [[nodiscard]] bool can_handle(godot::Node3D *p_target) const override;
    [[nodiscard]] godot::String get_gizmo_name() const override { return "SplineCageNode3D"; }
    [[nodiscard]] int32_t get_priority() const override { return 0; }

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
