#pragma once

/**
 * @file ideam_vr_spatial_rig_3d.h
 * @brief Trans-environment VR navigation, controller interaction, gizmo, and diegetic inspector rig.
 *
 * Operates identically inside the Godot Editor (mounted in a shared-`World3D` XR window by
 * `IdeamVRPlugin`) and inside runtime 3D scenes:
 * - 6DoF free-fly, vertical elevation, snap/smooth yaw turn, and grip grab-world-to-move locomotion.
 * - Priority-arbitrated controller rays: `SpatialPointer3D` (diegetic UI) > `IdeamGizmoSession`
 *   (3D gizmos) > 3D physics scene picking (synced with `EditorSelection` in editor mode).
 * - Wrist-mounted curved `Control3D` panels hosting `RuntimeInspector` and `RuntimeSceneTreeControl`
 *   backed by a shared `UIAtlasSubViewport`, plus `SpatialSceneTreeVisualizer3D` and `Labeller3D`.
 * - Decoupled `control_map` (`godot::Resource`) synchronization via `ToolRegistry` service hook
 *   `"vr.locomotion_profile"` (`IVRLocomotionProfileProvider`) with duck-typed property fallback.
 *
 * @note Thread-safety: Scene-tree Node; must be mutated and processed on the Godot main thread.
 */

#include "export.h"
#include "godot/controls/3d/control_3d.h"
#include "godot/controls/3d/control_3d_pool.h"
#include "godot/controls/3d/labeller_3d.h"
#include "godot/controls/3d/spatial_pointer_3d.h"
#include "godot/controls/3d/ui_atlas_subviewport.h"
#include "godot/controls/runtime_inspector.h"
#include "godot/gizmos/ideam_gizmo_backend.h"
#include "godot/utilities/ideam_undo_redo.h"
#include "godot/vr/runtime_scene_tree_control.h"
#include "godot/vr/spatial_scene_tree_visualizer_3d.h"
#include "godot/vr/vr_locomotion_interface.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/xr_camera3d.hpp>
#include <godot_cpp/classes/xr_controller3d.hpp>
#include <godot_cpp/classes/xr_origin3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Complete OpenXR spatial workstation rig with diegetic wrist panels, gizmo session, and scene-tree visualizer.
 */
class IDEAM_FOUNDATION_API IdeamVRSpatialRig3D : public godot::Node3D {
    GDCLASS(IdeamVRSpatialRig3D, godot::Node3D)

private:
    // --- XR Rig Hierarchy ---
    godot::XROrigin3D *xr_origin_ = nullptr;
    godot::XRCamera3D *xr_camera_ = nullptr;
    godot::XRController3D *left_controller_ = nullptr;
    godot::XRController3D *right_controller_ = nullptr;
    SpatialPointer3D *left_pointer_ = nullptr;
    SpatialPointer3D *right_pointer_ = nullptr;

    // --- Shared Diegetic UI & Wrist Inspector ---
    UIAtlasSubViewport *ui_atlas_ = nullptr;
    Control3D *wrist_inspector_panel_ = nullptr;
    RuntimeInspector *runtime_inspector_ = nullptr;
    Control3DPool *callout_pool_ = nullptr;
    Labeller3D *labeller_3d_ = nullptr;

    // --- In-Scene 3D SceneTree Visualizer & Hierarchy Panel ---
    SpatialSceneTreeVisualizer3D *scene_tree_visualizer_ = nullptr;
    Control3D *scene_tree_panel_ = nullptr;
    RuntimeSceneTreeControl *scene_tree_control_ = nullptr;

    // --- Trans-Environment Gizmo & Undo/Redo ---
    IdeamGizmoSession *gizmo_session_ = nullptr;
    godot::Ref<IdeamUndoRedo> undo_redo_;
    godot::Ref<godot::Resource> control_map_;

    // --- Locomotion Parameters ---
    float fly_speed_ = 3.5f;
    float vertical_speed_ = 2.5f;
    float snap_turn_degrees_ = 30.0f;
    float smooth_turn_speed_deg_ = 90.0f;
    bool use_snap_turn_ = true;
    bool right_hand_dominant_ = true;
    uint32_t scene_pick_collision_mask_ = 0xFFFFFFFFu;

    // --- Runtime Tracking ---
    godot::ObjectID target_root_id_;
    godot::ObjectID selected_node_id_;
    bool prev_dominant_trigger_ = false;
    bool prev_offhand_trigger_ = false;
    bool snap_turn_armed_ = true;
    bool world_grab_active_ = false;
    godot::Vector3 world_grab_anchor_;

    void _ensure_rig_nodes();
    void _reparent_wrist_panels();
    void _apply_locomotion_pod(const VRLocomotionProfilePOD &p_profile);
    void _sync_from_control_map();
    void _process_locomotion(double p_delta);
    void _process_controller_interaction(
        godot::XRController3D *p_ctrl,
        SpatialPointer3D *p_pointer,
        bool p_is_dominant,
        bool &r_prev_trigger
    );
    [[nodiscard]] godot::Node3D *_pick_scene_node_3d(const godot::Vector3 &p_origin, const godot::Vector3 &p_dir) const;
    void _apply_selection(godot::Node *p_node, godot::Node3D *p_node_3d);

    void _on_coordinator_snapshot_requested();
    void _on_coordinator_restored(const godot::Dictionary &p_snapshot);
    void _on_tree_panel_node_selected(godot::Node *p_node);
    void _on_tree_visualizer_toggled(bool p_enabled);
    void _on_tree_visualizer_xray_toggled(bool p_xray);

protected:
    static void _bind_methods();

public:
    IdeamVRSpatialRig3D() = default;
    ~IdeamVRSpatialRig3D() override = default;

    void _ready() override;
    void _exit_tree() override;
    void _process(double p_delta) override;

    // --- Configuration ---

    /** @brief Assigns an optional control-map resource and syncs VR locomotion parameters. */
    void set_control_map(const godot::Ref<godot::Resource> &p_map);
    /** @brief Returns the active control-map resource, or null if unassigned. */
    [[nodiscard]] godot::Ref<godot::Resource> get_control_map() const { return control_map_; }

    /** @brief Applies VR locomotion overrides from a dictionary (`fly_speed`, `vertical_speed`, `snap_turn_degrees`, `smooth_turn_speed_deg`, `use_snap_turn`, `right_hand_dominant`). */
    void apply_locomotion_profile(const godot::Dictionary &p_profile);

    /** @brief Assigns the `IdeamUndoRedo` facade used by the wrist `RuntimeInspector`. */
    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo);
    /** @brief Returns the active `IdeamUndoRedo` facade. */
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo_; }

    /** @brief Sets free-fly horizontal speed in meters/second (`[0.2, 30.0]`, clamped). */
    void set_fly_speed(float p_speed);
    /** @brief Returns free-fly horizontal speed in meters/second. */
    [[nodiscard]] float get_fly_speed() const noexcept { return fly_speed_; }

    /** @brief Sets vertical elevation speed in meters/second (`[0.2, 30.0]`, clamped). */
    void set_vertical_speed(float p_speed);
    /** @brief Returns vertical elevation speed in meters/second. */
    [[nodiscard]] float get_vertical_speed() const noexcept { return vertical_speed_; }

    /** @brief Sets discrete yaw snap-turn increment in degrees (`[5.0, 180.0]`, clamped). */
    void set_snap_turn_degrees(float p_degrees);
    /** @brief Returns discrete yaw snap-turn increment in degrees. */
    [[nodiscard]] float get_snap_turn_degrees() const noexcept { return snap_turn_degrees_; }

    /** @brief Sets continuous yaw turn rate in degrees/second (`[10.0, 360.0]`, clamped). */
    void set_smooth_turn_speed_deg(float p_deg_per_sec);
    /** @brief Returns continuous yaw turn rate in degrees/second. */
    [[nodiscard]] float get_smooth_turn_speed_deg() const noexcept { return smooth_turn_speed_deg_; }

    /** @brief Selects discrete snap turning (`true`) vs. continuous smooth turning (`false`). */
    void set_use_snap_turn(bool p_snap);
    /** @brief Returns `true` when snap turning is enabled. */
    [[nodiscard]] bool get_use_snap_turn() const noexcept { return use_snap_turn_; }

    /** @brief Sets right-hand dominance (`true`) or left-hand dominance (`false`) and reparents wrist panels. */
    void set_right_hand_dominant(bool p_right);
    /** @brief Returns `true` when the right hand is dominant for gizmo/selection rays. */
    [[nodiscard]] bool get_right_hand_dominant() const noexcept { return right_hand_dominant_; }

    /** @brief Shows or hides the wrist-mounted `RuntimeInspector` panel. */
    void set_wrist_inspector_visible(bool p_visible);
    /** @brief Returns `true` if the wrist inspector panel is visible. */
    [[nodiscard]] bool is_wrist_inspector_visible() const;

    /** @brief Sets the scene root tracked by `SpatialSceneTreeVisualizer3D` and `RuntimeSceneTreeControl`. */
    void set_target_scene_root(godot::Node *p_root);
    /** @brief Returns the active target scene root `Node`, or `nullptr`. */
    [[nodiscard]] godot::Node *get_target_scene_root() const;

    /** @brief Enables or disables the in-scene 3D SceneTree line visualizer. */
    void set_scene_tree_visualizer_enabled(bool p_enabled);
    /** @brief Returns `true` if the 3D SceneTree line visualizer is enabled. */
    [[nodiscard]] bool is_scene_tree_visualizer_enabled() const;

    /** @brief Shows or hides the wrist-mounted `RuntimeSceneTreeControl` panel. */
    void set_scene_tree_panel_visible(bool p_visible);
    /** @brief Returns `true` if the wrist SceneTree hierarchy panel is visible. */
    [[nodiscard]] bool is_scene_tree_panel_visible() const;

    // --- Selection & Sub-System Accessors ---

    /** @brief Selects `p_node` for gizmo manipulation, wrist inspection, and lineage highlighting. */
    void select_node(godot::Node3D *p_node);
    /** @brief Selects any `Node` (including non-`Node3D` nodes) for wrist inspection and lineage highlighting. */
    void select_any_node(godot::Node *p_node);
    /** @brief Returns the currently selected `Node3D`, or `nullptr` if none or non-3D. */
    [[nodiscard]] godot::Node3D *get_selected_node() const;

    /** @brief Returns the internal `XROrigin3D`. */
    [[nodiscard]] godot::XROrigin3D *get_xr_origin() const noexcept { return xr_origin_; }
    /** @brief Returns the internal `XRCamera3D`. */
    [[nodiscard]] godot::XRCamera3D *get_xr_camera() const noexcept { return xr_camera_; }
    /** @brief Returns the shared `UIAtlasSubViewport` backing wrist panels and callouts. */
    [[nodiscard]] UIAtlasSubViewport *get_ui_atlas() const noexcept { return ui_atlas_; }
    /** @brief Returns the wrist-bound `RuntimeInspector`. */
    [[nodiscard]] RuntimeInspector *get_runtime_inspector() const noexcept { return runtime_inspector_; }
    /** @brief Returns the trans-environment `IdeamGizmoSession`. */
    [[nodiscard]] IdeamGizmoSession *get_gizmo_session() const noexcept { return gizmo_session_; }
    /** @brief Returns the pooled `Control3DPool` for world-space callouts. */
    [[nodiscard]] Control3DPool *get_callout_pool() const noexcept { return callout_pool_; }
    /** @brief Returns the camera-attached `Labeller3D`. */
    [[nodiscard]] Labeller3D *get_labeller_3d() const noexcept { return labeller_3d_; }
    /** @brief Returns the `SpatialSceneTreeVisualizer3D`. */
    [[nodiscard]] SpatialSceneTreeVisualizer3D *get_scene_tree_visualizer() const noexcept { return scene_tree_visualizer_; }
    /** @brief Returns the wrist-bound `RuntimeSceneTreeControl`. */
    [[nodiscard]] RuntimeSceneTreeControl *get_scene_tree_control() const noexcept { return scene_tree_control_; }
    /** @brief Returns the wrist `Control3D` hosting `RuntimeSceneTreeControl`. */
    [[nodiscard]] Control3D *get_scene_tree_panel() const noexcept { return scene_tree_panel_; }
};

} // namespace ideam::godot_ext
