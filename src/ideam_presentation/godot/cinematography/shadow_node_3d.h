#pragma once

/**
 * @file shadow_node_3d.h
 * @brief General-purpose transform-shadowing `Node3D` (`ShadowNode3D`) supporting
 *        multiplicative scalars, additive offsets, anchor/portal relative spaces,
 *        exponential damping, and XR head/eye pose tracking.
 *
 * Extracted from the original `ShadowCamera3D` concept so any `Node3D` (enemies mirroring
 * player movements, portals, 3D skybox anchors, mirrors, or XR rigs) can shadow a source
 * with optional per-axis scale and offset transforms.
 *
 * @note Thread-safety: Scene-tree Node; all mutations and `sync_now()` calls must run on
 *       the Godot main thread.
 */

#include "export.h"
#include "core/cinematography/cinematography_common.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Node3D that samples a source transform (or XR eye pose) and applies multiplicative
 *        scalars and additive offsets onto `self` or a target `Node3D`.
 */
class IDEAM_PRESENTATION_API ShadowNode3D : public godot::Node3D {
    GDCLASS(ShadowNode3D, godot::Node3D)

public:
    enum SpaceMode : int32_t {
        SPACE_GLOBAL          = static_cast<int32_t>(core::ShadowSpaceMode::GLOBAL),
        SPACE_LOCAL           = static_cast<int32_t>(core::ShadowSpaceMode::LOCAL),
        SPACE_ANCHOR_RELATIVE = static_cast<int32_t>(core::ShadowSpaceMode::ANCHOR_RELATIVE),
        SPACE_PORTAL_RELATIVE = static_cast<int32_t>(core::ShadowSpaceMode::PORTAL_RELATIVE)
    };

    enum ApplyOrder : int32_t {
        ORDER_SCALE_THEN_OFFSET = static_cast<int32_t>(core::ShadowApplyOrder::SCALE_THEN_OFFSET),
        ORDER_OFFSET_THEN_SCALE = static_cast<int32_t>(core::ShadowApplyOrder::OFFSET_THEN_SCALE)
    };

    enum ProcessPhase : int32_t {
        PHASE_IDLE    = 0,
        PHASE_PHYSICS = 1,
        PHASE_MANUAL  = 2
    };

    enum XREyeMode : int32_t {
        XR_TRACK_NODE_POSE   = static_cast<int32_t>(core::XREyeTrackMode::NODE_POSE),
        XR_TRACK_CENTER_HEAD = static_cast<int32_t>(core::XREyeTrackMode::CENTER_HEAD),
        XR_TRACK_LEFT_EYE    = static_cast<int32_t>(core::XREyeTrackMode::LEFT_EYE),
        XR_TRACK_RIGHT_EYE   = static_cast<int32_t>(core::XREyeTrackMode::RIGHT_EYE)
    };

    enum XRIPDScaleMode : int32_t {
        IPD_MATCH_POSITION_SCALAR = static_cast<int32_t>(core::XRIPDScaleMode::MATCH_POSITION_SCALAR),
        IPD_UNITY_WORLD_SCALE     = static_cast<int32_t>(core::XRIPDScaleMode::UNITY_WORLD_SCALE),
        IPD_CUSTOM_SCALE          = static_cast<int32_t>(core::XRIPDScaleMode::CUSTOM_IPD_SCALE)
    };

private:
    bool enabled_              = true;
    int32_t space_mode_        = SPACE_GLOBAL;
    int32_t apply_order_       = ORDER_SCALE_THEN_OFFSET;
    int32_t process_phase_     = PHASE_IDLE;

    godot::NodePath source_node_path_;
    godot::NodePath target_node_path_;
    godot::NodePath source_anchor_path_;
    godot::NodePath target_anchor_path_;
    godot::NodePath xr_origin_path_;

    bool sync_position_        = true;
    bool sync_rotation_        = true;
    bool sync_scale_           = true;

    godot::Vector3 position_scalar_ = godot::Vector3(1.0f, 1.0f, 1.0f);
    godot::Vector3 position_offset_ = godot::Vector3(0.0f, 0.0f, 0.0f);
    godot::Vector3 rotation_scalar_ = godot::Vector3(1.0f, 1.0f, 1.0f);
    godot::Vector3 rotation_offset_ = godot::Vector3(0.0f, 0.0f, 0.0f); // Degrees
    godot::Vector3 scale_scalar_    = godot::Vector3(1.0f, 1.0f, 1.0f);
    godot::Vector3 scale_offset_    = godot::Vector3(0.0f, 0.0f, 0.0f);

    float damping_speed_       = 0.0f;

    int32_t xr_eye_mode_       = XR_TRACK_NODE_POSE;
    int32_t xr_ipd_scale_mode_ = IPD_MATCH_POSITION_SCALAR;
    float xr_custom_ipd_scale_ = 1.0f;

    bool coordinator_managed_  = false;
    bool has_prev_output_      = false;
    core::ShadowTransformOutputPOD prev_output_{};
    godot::Transform3D last_synced_transform_;

    void _update_process_flags();
    [[nodiscard]] godot::Node3D *_resolve_node3d(const godot::NodePath &p_path) const;

protected:
    static void _bind_methods();

public:
    ShadowNode3D() = default;
    ~ShadowNode3D() override = default;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;
    void _process(double p_delta) override;
    void _physics_process(double p_delta) override;

    void set_enabled(bool p_enabled);
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    void set_space_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_space_mode() const noexcept { return space_mode_; }

    void set_apply_order(int32_t p_order);
    [[nodiscard]] int32_t get_apply_order() const noexcept { return apply_order_; }

    void set_process_phase(int32_t p_phase);
    [[nodiscard]] int32_t get_process_phase() const noexcept { return process_phase_; }

    void set_source_node_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_source_node_path() const { return source_node_path_; }

    void set_target_node_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_target_node_path() const { return target_node_path_; }

    void set_source_anchor_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_source_anchor_path() const { return source_anchor_path_; }

    void set_target_anchor_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_target_anchor_path() const { return target_anchor_path_; }

    void set_xr_origin_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_xr_origin_path() const { return xr_origin_path_; }

    void set_sync_position(bool p_sync);
    [[nodiscard]] bool get_sync_position() const noexcept { return sync_position_; }

    void set_sync_rotation(bool p_sync);
    [[nodiscard]] bool get_sync_rotation() const noexcept { return sync_rotation_; }

    void set_sync_scale(bool p_sync);
    [[nodiscard]] bool get_sync_scale() const noexcept { return sync_scale_; }

    void set_position_scalar(const godot::Vector3 &p_scalar);
    [[nodiscard]] godot::Vector3 get_position_scalar() const noexcept { return position_scalar_; }

    void set_position_offset(const godot::Vector3 &p_offset);
    [[nodiscard]] godot::Vector3 get_position_offset() const noexcept { return position_offset_; }

    void set_rotation_scalar(const godot::Vector3 &p_scalar);
    [[nodiscard]] godot::Vector3 get_rotation_scalar() const noexcept { return rotation_scalar_; }

    void set_rotation_offset(const godot::Vector3 &p_offset_deg);
    [[nodiscard]] godot::Vector3 get_rotation_offset() const noexcept { return rotation_offset_; }

    void set_scale_scalar(const godot::Vector3 &p_scalar);
    [[nodiscard]] godot::Vector3 get_scale_scalar() const noexcept { return scale_scalar_; }

    void set_scale_offset(const godot::Vector3 &p_offset);
    [[nodiscard]] godot::Vector3 get_scale_offset() const noexcept { return scale_offset_; }

    void set_damping_speed(float p_speed);
    [[nodiscard]] float get_damping_speed() const noexcept { return damping_speed_; }

    void set_xr_eye_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_xr_eye_mode() const noexcept { return xr_eye_mode_; }

    void set_xr_ipd_scale_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_xr_ipd_scale_mode() const noexcept { return xr_ipd_scale_mode_; }

    void set_xr_custom_ipd_scale(float p_scale);
    [[nodiscard]] float get_xr_custom_ipd_scale() const noexcept { return xr_custom_ipd_scale_; }

    /** @brief Evaluates and applies the shadowed transform immediately using `p_delta`. */
    godot::Transform3D sync_now(float p_delta = 0.0f);

    /** @brief Clears cached damping history so the next sync snaps immediately. */
    void reset_damping() noexcept { has_prev_output_ = false; }

    /** @brief Returns the most recently evaluated `Transform3D`. */
    [[nodiscard]] godot::Transform3D get_last_synced_transform() const noexcept { return last_synced_transform_; }

    /** @brief Convenience preset configuring `ShadowNode3D` as a Valve-style 3D skybox anchor follower. */
    void configure_skybox_3d(float p_scale = 0.0625f);

    /** @brief Convenience preset configuring `ShadowNode3D` for a 180-degree Y-inverted portal anchor pair. */
    void configure_portal_pair(const godot::NodePath &p_entry_anchor, const godot::NodePath &p_exit_anchor);

    /** @brief Builds the pure-core `ShadowTransformConfigPOD` representing this node's settings and anchors. */
    [[nodiscard]] core::ShadowTransformConfigPOD build_config_pod() const;

    /** @brief Samples `source_node` or active XR eye pose into `r_input` for DOD batch evaluation. */
    bool stage_for_dod(uint32_t p_slot, core::ShadowTransformInputPOD &r_input, core::ShadowTransformConfigPOD &r_config) const;

    /** @brief Applies an evaluated `ShadowTransformOutputPOD` onto the resolved target `Node3D`. */
    void apply_dod_output(const core::ShadowTransformOutputPOD &p_output, bool p_emit_signal = true);

    /** @brief Internal flag toggled by `DataOrientedCinematography` when batch-driven. */
    void set_coordinator_managed(bool p_managed);
    [[nodiscard]] bool is_coordinator_managed() const noexcept { return coordinator_managed_; }
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ShadowNode3D::SpaceMode);
VARIANT_ENUM_CAST(ideam::godot_ext::ShadowNode3D::ApplyOrder);
VARIANT_ENUM_CAST(ideam::godot_ext::ShadowNode3D::ProcessPhase);
VARIANT_ENUM_CAST(ideam::godot_ext::ShadowNode3D::XREyeMode);
VARIANT_ENUM_CAST(ideam::godot_ext::ShadowNode3D::XRIPDScaleMode);
