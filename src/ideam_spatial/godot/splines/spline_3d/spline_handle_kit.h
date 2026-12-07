#pragma once

#include "export.h"

/**
 * spline_handle_kit.h
 * Composable, trans-environment 3D spline handle & drag helper kit (`SplineHandleKit`)
 * in `src/godot/splines/spline_3d/`.
 *
 * Extracted from `Spline3DGizmo` so any `IdeamGizmo` subclass (`Spline3DGizmo`,
 * `SplineCageGizmo`, `CharacterScaffoldGizmo`, `FormScaffoldGizmo`, `CSGSplineGizmo`)
 * can embed interactive 3D spline curves, anchor handles, tangent stalks, section
 * midpoint splits, Bishop frames, and AABB scale/rotate cages across all 4 `IdeamGizmo`
 * contexts without duplicating ray-plane projection or undo/redo logic.
 *
 * Handle ID Layout (per spline block, starting at `handle_id_base`):
 *   - `[base + 0     .. base + 9999 ]` : Primary 3D anchor points
 *   - `[base + 10000 .. base + 19999]` : Back tangent handles
 *   - `[base + 20000 .. base + 29999]` : Fore tangent handles
 *   - `[base + 30000 .. base + 39999]` : Section midpoint split handles
 *   - `base + 40000`                   : AABB uniform/axis scale handle
 *   - `base + 40001`                   : AABB Y-axis rotation handle
 *
 * Multi-spline gizmos space consecutive splines by `HANDLE_BLOCK_STRIDE` (`100000`).
 */

#include "godot/gizmos/ideam_gizmo_draw_list.h"
#include "godot/utilities/ideam_undo_redo.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <functional>

namespace ideam::godot_ext {

enum class SplineHandleKind : int32_t {
    INVALID       = -1,
    ANCHOR        = 0,
    BACK_TANGENT  = 1,
    FORE_TANGENT  = 2,
    SECTION_SPLIT = 3,
    AABB_SCALE    = 4,
    AABB_ROTATE_Y = 5
};

struct DecodedSplineHandle {
    SplineHandleKind kind = SplineHandleKind::INVALID;
    int32_t index         = -1;

    [[nodiscard]] bool is_valid() const noexcept {
        return kind != SplineHandleKind::INVALID;
    }
};

struct SplineHandleEmitOptions {
    int32_t handle_id_base             = 0;
    godot::Transform3D local_transform = godot::Transform3D();

    int subdivisions           = 12;
    int selected_section_index = -1;

    bool emit_curve          = true;
    bool emit_anchors        = true;
    bool emit_tangents       = true;
    bool emit_section_splits = true;
    bool emit_bishop_frames  = false;
    bool emit_aabb_cage      = true;

    godot::Vector3 up_vector  = godot::Vector3(0.0f, 1.0f, 0.0f);
    real_t anchor_radius      = static_cast<real_t>(0.055);
    real_t tangent_radius     = static_cast<real_t>(0.04);
    real_t split_radius       = static_cast<real_t>(0.035);
    real_t aabb_handle_radius = static_cast<real_t>(0.05);
    real_t bishop_axis_length = static_cast<real_t>(0.35);

    /// Optional prefix prepended to handle labels (e.g., "Meridian 0 ").
    godot::String label_prefix;

    /// If `GIZMO_ROLE_DEFAULT`, curve sections use per-curve-type semantic roles.
    /// Otherwise overrides non-selected section curve color (e.g., CSG op color coding).
    GizmoSemanticRole curve_role_override = GIZMO_ROLE_DEFAULT;
    GizmoSemanticRole anchor_role         = GIZMO_HANDLE_SPLINE_ANCHOR;
    uint32_t state_flags                  = GIZMO_STATE_NONE;

    /// Optional filter returning false to suppress duplicate anchor/tangent handles
    /// (e.g., shared poles or meridian-rib junctions owned by another spline in a cage).
    std::function<bool(int32_t p_point_index)> anchor_filter;

    /// Convenience helper aligning visibility toggles with `IdeamSpatialToolbar` spline modes.
    void apply_tool_mode(const godot::StringName &p_mode, bool p_force_frames = false) {
        const bool is_default = (p_mode == godot::StringName());
        emit_tangents         = (is_default || p_mode == godot::StringName("edit") || p_mode == godot::StringName("tangents"));
        emit_section_splits   = (is_default || p_mode == godot::StringName("edit") || p_mode == godot::StringName("split"));
        emit_bishop_frames    = p_force_frames || (p_mode == godot::StringName("frames"));
    }
};

struct SplineHandleDragState {
    godot::Dictionary initial_snapshot;
    godot::Variant initial_value;
    godot::Vector3 initial_handle_pos = godot::Vector3(0.0f, 0.0f, 0.0f);
    godot::AABB initial_aabb;
    int32_t handle_id_base = 0;
    bool limit_reached     = false;
    bool active            = false;
};

struct SplineHandleDragOptions {
    int32_t handle_id_base                             = 0;
    godot::Transform3D local_transform                 = godot::Transform3D();
    godot::BitField<godot::KeyModifierMask> modifiers  = 0;

    /// Optional clamp callback in spline-local coordinates (e.g., BodyPlan limits or symmetry plane).
    std::function<godot::Vector3(
        SplineHandleKind p_kind,
        int32_t p_index,
        const godot::Vector3 &p_proposed_local,
        bool &r_clamped
    )> clamp_position_cb;

    /// Optional post-mutation hook invoked after an anchor or tangent point changes
    /// (e.g., propagating pinned pole/junction edits or bilateral mirroring in a spline cage).
    std::function<void(
        SplineHandleKind p_kind,
        int32_t p_index,
        const godot::Vector3 &p_applied_local
    )> on_point_mutated_cb;
};

struct SplineHandleUpdateResult {
    bool handled               = false;
    bool mutated               = false;
    bool limit_reached         = false;
    SplineHandleKind kind      = SplineHandleKind::INVALID;
    int32_t index              = -1;
    int32_t selected_point     = -1;
    int32_t selected_section   = -1;
    godot::Vector3 new_value   = godot::Vector3(0.0f, 0.0f, 0.0f);
};

struct SplineHandleCommitOptions {
    int32_t handle_id_base      = 0;
    bool commit_to_spline_undo  = true;
    godot::String action_prefix = "Spline3D";

    /// Invoked after a section split inserts a new anchor point (passes inserted point index).
    std::function<void(int32_t p_inserted_point_index)> on_section_split_cb;
};

class IDEAM_SPATIAL_API SplineHandleKit {
public:
    static constexpr int32_t HANDLE_ANCHOR_OFFSET        = 0;
    static constexpr int32_t HANDLE_BACK_OFFSET          = 10000;
    static constexpr int32_t HANDLE_FORE_OFFSET          = 20000;
    static constexpr int32_t HANDLE_SECTION_SPLIT_OFFSET = 30000;
    static constexpr int32_t HANDLE_AABB_SCALE_OFFSET    = 40000;
    static constexpr int32_t HANDLE_AABB_ROTATE_Y_OFFSET = 40001;
    static constexpr int32_t HANDLE_BLOCK_STRIDE         = 100000;

    // --- Handle ID Encoding & Decoding ---

    [[nodiscard]] static constexpr int32_t make_slot_base(
        int32_t p_slot_index,
        int32_t p_base_offset = 0,
        int32_t p_stride = HANDLE_BLOCK_STRIDE
    ) noexcept {
        return p_base_offset + (p_slot_index * p_stride);
    }

    [[nodiscard]] static constexpr int32_t resolve_slot_index(
        int32_t p_raw_handle_id,
        int32_t p_base_offset = 0,
        int32_t p_stride = HANDLE_BLOCK_STRIDE
    ) noexcept {
        if (p_stride <= 0 || p_raw_handle_id < p_base_offset) {
            return -1;
        }
        return (p_raw_handle_id - p_base_offset) / p_stride;
    }

    [[nodiscard]] static DecodedSplineHandle decode_handle_id(
        int32_t p_raw_handle_id,
        int32_t p_handle_base = 0
    ) noexcept;

    [[nodiscard]] static GizmoSemanticRole role_for_curve_type(
        SplineCurveType p_type,
        bool p_selected
    ) noexcept;

    // --- Spatial Projection ---

    /**
     * Projects a camera ray onto the view-aligned plane passing through `p_plane_origin_spline`
     * (in spline-local coordinates) and returns the intersection in spline-local coordinates.
     */
    [[nodiscard]] static godot::Vector3 project_ray_to_spline_plane(
        const godot::Node3D *p_target,
        const godot::Transform3D &p_spline_to_target,
        const GizmoRay &p_ray,
        const godot::Vector3 &p_plane_origin_spline
    );

    // --- Draw List Emission & Handle Metadata ---

    static void emit_draw_list(
        const godot::Ref<Spline3DResource> &p_spline,
        IdeamGizmoDrawList &r_out,
        const SplineHandleEmitOptions &p_opts = SplineHandleEmitOptions()
    );

    [[nodiscard]] static godot::String get_handle_name(
        int32_t p_handle_id,
        int32_t p_handle_base = 0,
        const godot::String &p_label_prefix = godot::String()
    );

    [[nodiscard]] static godot::Variant get_handle_value(
        const godot::Ref<Spline3DResource> &p_spline,
        int32_t p_handle_id,
        int32_t p_handle_base = 0
    );

    // --- Drag Lifecycle ---

    static bool begin_drag(
        const godot::Ref<Spline3DResource> &p_spline,
        int32_t p_handle_id,
        SplineHandleDragState &r_state,
        int32_t p_handle_base = 0
    );

    static SplineHandleUpdateResult update_drag(
        const godot::Node3D *p_target,
        const godot::Ref<Spline3DResource> &p_spline,
        int32_t p_handle_id,
        const GizmoRay &p_ray,
        SplineHandleDragState &r_state,
        const SplineHandleDragOptions &p_opts = SplineHandleDragOptions()
    );

    [[nodiscard]] static godot::Ref<IdeamUndoRedo> resolve_fallback_undo_redo(
        const godot::Ref<IdeamUndoRedo> &p_primary = godot::Ref<IdeamUndoRedo>()
    );

    static bool commit_drag(
        const godot::Ref<Spline3DResource> &p_spline,
        int32_t p_handle_id,
        bool p_cancel,
        SplineHandleDragState &r_state,
        const godot::Ref<IdeamUndoRedo> &p_fallback_undo_redo = godot::Ref<IdeamUndoRedo>(),
        const SplineHandleCommitOptions &p_opts = SplineHandleCommitOptions()
    );
};

} // namespace ideam::godot_ext
