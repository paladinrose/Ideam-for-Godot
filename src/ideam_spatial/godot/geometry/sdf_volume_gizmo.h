#pragma once

/**
 * @file sdf_volume_gizmo.h
 * @brief Trans-environment `IdeamGizmo` for `SDFVolumeNode3D` (`ideam_spatial/godot/geometry/`).
 *
 * Renders:
 * - Volume bounding box (plus empty-volume prompt label).
 * - Always-visible wireframe cages for subtracted ("carve") layers so negative shapes stay selectable.
 * - Highlighted wireframe silhouette + 3-axis move handles + dimension / smooth-k / rounding handles
 *   for the selected layer, plus unselected-layer click-to-select diamond handles.
 * - Slice diagnostic frame and offset drag handle when `slice_preview_enabled` is active.
 */

#include "export.h"
#include "godot/geometry/sdf_volume_node_3d.h"
#include "godot/gizmos/ideam_gizmo.h"

#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Interactive 3D gizmo editing `SDFVolumeNode3D` CSG layers and slice preview offset.
 */
class IDEAM_SPATIAL_API SDFVolumeGizmo : public IdeamGizmo {
    GDCLASS(SDFVolumeGizmo, IdeamGizmo)

public:
    static constexpr int32_t HANDLE_MOVE_X            = 0;
    static constexpr int32_t HANDLE_MOVE_Y            = 1;
    static constexpr int32_t HANDLE_MOVE_Z            = 2;
    static constexpr int32_t HANDLE_SIZE_X            = 3;
    static constexpr int32_t HANDLE_SIZE_Y            = 4;
    static constexpr int32_t HANDLE_SIZE_Z            = 5;
    static constexpr int32_t HANDLE_CAPSULE_A         = 6;
    static constexpr int32_t HANDLE_CAPSULE_B         = 7;
    static constexpr int32_t HANDLE_SMOOTH_K          = 8;
    static constexpr int32_t HANDLE_ROUNDING          = 9;
    static constexpr int32_t HANDLE_SLICE_OFFSET      = 10;
    static constexpr int32_t HANDLE_LAYER_SELECT_BASE = 100;

private:
    struct DragSnapshot {
        int32_t handle_id = -1;
        int32_t layer_idx = -1;
        godot::TypedArray<godot::Dictionary> layers_before;
        float slice_offset_before = 0.0f;
    };

    mutable godot::HashMap<uint64_t, DragSnapshot> drag_snapshots_;

    static void _draw_layer_wireframe(
        IdeamGizmoDrawList &r_out,
        const godot::Dictionary &p_layer,
        GizmoSemanticRole p_role,
        uint32_t p_state_flags
    );
    [[nodiscard]] static godot::Vector3 _get_layer_center(const godot::Dictionary &p_layer);
    [[nodiscard]] static bool _is_subtract_combine(int p_combine) noexcept;
    [[nodiscard]] static bool _is_smooth_combine(int p_combine) noexcept;
    [[nodiscard]] static float _project_ray_onto_axis(
        const godot::Vector3 &p_ray_origin,
        const godot::Vector3 &p_ray_dir,
        const godot::Vector3 &p_anchor,
        const godot::Vector3 &p_axis
    ) noexcept;

protected:
    static void _bind_methods() {}

public:
    SDFVolumeGizmo() = default;
    ~SDFVolumeGizmo() override = default;

    [[nodiscard]] bool can_handle(godot::Node3D *p_target) const override;
    [[nodiscard]] godot::String get_gizmo_name() const override { return "SDFVolumeGizmo"; }
    [[nodiscard]] int32_t get_priority() const override { return 10; }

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

    void on_handle_drag_begin(godot::Node3D *p_target, int32_t p_handle_id, const GizmoRay &p_ray) override;
    void on_handle_drag_update(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        const GizmoRay &p_ray,
        godot::BitField<godot::KeyModifierMask> p_modifiers
    ) override;
    void on_handle_drag_commit(godot::Node3D *p_target, int32_t p_handle_id, bool p_cancel) override;
    bool on_handle_clicked(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        godot::BitField<godot::KeyModifierMask> p_modifiers
    ) override;
};

} // namespace ideam::godot_ext
