#pragma once

/**
 * @file character_scaffold_gizmo.h
 * @brief Tool 1 — BodyPlan-Clamped Character Scaffolding Gizmo (`CharacterScaffoldGizmo`, `IdeamGizmo`)
 *        in `src/ideam_spatial/godot/characters/`.
 *
 * Composes Loomis scaffolding guides (Proportion Ruler Staff, Center-of-Gravity Plumb Line,
 * bone/socket hierarchy) with interactive BodyPlan-clamped handles on `LoomisCharacterNode3D`:
 *   - Ruler Base-Unit Handle (`HANDLE_RULER_BASE_UNIT`): drags canonical stature/head height
 *     clamped to `BodyPlanResource::find_parameter_bound()`, applying `BodyPlanCouplingRule`s live.
 *   - Scaffold Volume Handles (`HANDLE_SCAFFOLD_NODE_BASE + node_id`): drags volumetric scaffold
 *     offsets clamped to BodyPlan limits, mirroring bilateral partner handles in lockstep unless
 *     details mode is enabled, tinting handles with `GIZMO_STATE_LIMIT_REACHED` when hitting min/max
 *     bounds, and committing atomically via `IdeamUndoRedo`.
 */

#include "export.h"
#include "godot/gizmos/ideam_gizmo.h"
#include "godot/splines/spline_3d/spline_handle_kit.h"

#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief BodyPlan-clamped viewport gizmo for editing character stature rulers, scaffold joints, and spline cages.
 */
class IDEAM_SPATIAL_API CharacterScaffoldGizmo : public IdeamGizmo {
    GDCLASS(CharacterScaffoldGizmo, IdeamGizmo)

public:
    static constexpr int32_t HANDLE_RULER_BASE_UNIT    = 0;
    static constexpr int32_t HANDLE_SCAFFOLD_NODE_BASE = 100;
    static constexpr int32_t HANDLE_CAGE_BASE          = 100000;

private:
    struct DragState {
        int32_t handle_id = -1;
        godot::String param_name;
        real_t initial_param_value = static_cast<real_t>(0.0);
        godot::Vector3 initial_offset;
        int32_t partner_node_id = -1;
        godot::Vector3 initial_partner_offset;
        int32_t cage_node_id  = -1;
        int32_t cage_slot_idx = -1;
        godot::Dictionary initial_cage_snapshot;
        godot::Dictionary initial_partner_cage_snapshot;
        SplineHandleDragState spline_state;
        bool is_cage_drag    = false;
        bool symmetry_active = false;
        bool limit_reached   = false;
        bool active          = false;
    };

    mutable godot::HashMap<uint64_t, DragState> active_drags_;
    mutable godot::HashMap<uint64_t, int32_t> selected_cage_nodes_;

protected:
    static void _bind_methods() {}

public:
    CharacterScaffoldGizmo();
    ~CharacterScaffoldGizmo() override = default;

    [[nodiscard]] bool can_handle(godot::Node3D *p_target) const override;
    [[nodiscard]] godot::String get_gizmo_name() const override { return "IdeamCharacterScaffoldGizmo"; }
    [[nodiscard]] int32_t get_priority() const override { return 5; }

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

    bool on_handle_clicked(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        godot::BitField<godot::KeyModifierMask> p_modifiers
    ) override;

    void set_selected_cage_node_id(godot::Node3D *p_target, int32_t p_node_id);
    [[nodiscard]] int32_t get_selected_cage_node_id(godot::Node3D *p_target) const;
};

} // namespace ideam::godot_ext
