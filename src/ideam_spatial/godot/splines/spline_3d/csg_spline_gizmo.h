#pragma once

#include "export.h"

/**
 * csg_spline_gizmo.h
 * Trans-Environment `IdeamGizmo` for `CSGSplineNode3D` (`src/godot/splines/spline_3d/`).
 *
 * Works identically across all 4 `IdeamGizmo` contexts:
 *   - Color-codes curves & bounding cages by `CSGSplineOperation` (Union = cobalt/anchor,
 *     Difference = coral/limit, Intersection = amber/ruler, XOR = violet/feature).
 *   - Delegates interactive control-point sculpting to `SplineHandleKit` for either a
 *     `SplineCageVolumeResource` operand (with pin deduplication + bilateral symmetry)
 *     or a swept `Spline3DResource` tube operand.
 *   - Draws dimmed curve previews of child `CSGSplineNode3D` operands and highlights
 *     live boolean intersection seams (`GIZMO_LINE_SEAM_HOLE`).
 */

#include "godot/gizmos/ideam_gizmo.h"
#include "godot/splines/spline_3d/csg_spline_node_3d.h"
#include "godot/splines/spline_3d/spline_handle_kit.h"

#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace ideam::godot_ext {

class IDEAM_SPATIAL_API CSGSplineGizmo : public IdeamGizmo {
    GDCLASS(CSGSplineGizmo, IdeamGizmo)

private:
    struct CSGDragState {
        bool is_cage_operand = false;
        int32_t slot_index   = 0;
        godot::Dictionary initial_cage_snapshot;
        SplineHandleDragState spline_state;
        bool active = false;
    };

    mutable godot::HashMap<uint64_t, CSGDragState> active_drags_;

    [[nodiscard]] static GizmoSemanticRole _role_for_csg_op(CSGSplineOperation p_op) noexcept;
    static void _emit_child_previews(
        const CSGSplineNode3D *p_node,
        const godot::Transform3D &p_local_to_root,
        IdeamGizmoDrawList &r_out
    );

protected:
    static void _bind_methods();

public:
    CSGSplineGizmo() = default;
    ~CSGSplineGizmo() override = default;

    [[nodiscard]] bool can_handle(godot::Node3D *p_target) const override;
    [[nodiscard]] godot::String get_gizmo_name() const override { return "CSGSplineNode3D"; }
    [[nodiscard]] int32_t get_priority() const override { return 1; }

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
