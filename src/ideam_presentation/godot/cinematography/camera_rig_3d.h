#pragma once

/**
 * @file camera_rig_3d.h
 * @brief Virtual DOD camera shot rig (`CameraRig3D`) supporting static, damped follow/look-at,
 *        Tier 1 `Spline3DResource` / `SplineNode3D` rail tracking (with Bishop RMF frames),
 *        spherical orbits, deterministic `SeedStreamPOD` shake, and `XRComfortMode` VR safety.
 *
 * @note Thread-safety: Scene-tree Node; all mutations and `evaluate_rig()` calls must run
 *       on the Godot main thread.
 */

#include "export.h"
#include "core/cinematography/cinematography_common.h"
#include "godot/cinematography/camera_lens_profile_resource.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_3d/spline_node3d.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Virtual camera rig feeding `DataOrientedCinematography` priority blending with
 *        optional `IdeamSplines` rail hooks and XR comfort constraints.
 */
class IDEAM_PRESENTATION_API CameraRig3D : public godot::Node3D {
    GDCLASS(CameraRig3D, godot::Node3D)

public:
    enum RigMode : int32_t {
        RIG_STATIC            = static_cast<int32_t>(core::CameraRigMode::STATIC),
        RIG_FOLLOW_LOOK_AT    = static_cast<int32_t>(core::CameraRigMode::FOLLOW_LOOK_AT),
        RIG_SPLINE_RAIL       = static_cast<int32_t>(core::CameraRigMode::SPLINE_RAIL),
        RIG_ORBIT             = static_cast<int32_t>(core::CameraRigMode::ORBIT),
        RIG_XR_COMFORT_ANCHOR = static_cast<int32_t>(core::CameraRigMode::XR_COMFORT_ANCHOR)
    };

    enum XRComfort : int32_t {
        COMFORT_FULL_6DOF                    = static_cast<int32_t>(core::XRComfortMode::FULL_6DOF),
        COMFORT_HORIZON_LOCKED_NO_ROLL       = static_cast<int32_t>(core::XRComfortMode::HORIZON_LOCKED_NO_ROLL),
        COMFORT_TRANSLATION_ONLY_NO_PITCH_ROLL = static_cast<int32_t>(core::XRComfortMode::TRANSLATION_ONLY_NO_PITCH_ROLL),
        COMFORT_SNAP_CUT_ONLY                = static_cast<int32_t>(core::XRComfortMode::SNAP_CUT_ONLY)
    };

private:
    bool active_               = true;
    int32_t priority_          = 0;
    float blend_weight_        = 1.0f;
    int32_t rig_mode_          = RIG_STATIC;
    int32_t xr_comfort_mode_   = COMFORT_HORIZON_LOCKED_NO_ROLL;

    godot::Ref<CameraLensProfileResource> lens_profile_;
    float fov_                 = 75.0f;
    float near_plane_          = 0.05f;
    float far_plane_           = 4000.0f;

    godot::NodePath follow_target_path_;
    godot::NodePath look_at_target_path_;
    godot::Vector3 follow_offset_ = godot::Vector3(0.0f, 2.0f, 5.0f);
    float position_damping_       = 8.0f;
    float rotation_damping_       = 10.0f;

    // --- Optional Tier 1 Spline Rail Hooks ---
    godot::Ref<Spline3DResource> rail_spline_;
    godot::NodePath rail_spline_node_path_;
    float rail_percent_                   = 0.0f;
    float rail_speed_                     = 0.0f;
    bool rail_loop_                       = true;
    bool rail_use_bishop_frames_          = true;
    bool rail_auto_project_follow_target_ = false;

    // --- Orbit Parameters ---
    float orbit_radius_            = 5.0f;
    float orbit_pitch_deg_         = -15.0f;
    float orbit_yaw_deg_           = 0.0f;
    float orbit_angular_speed_deg_ = 0.0f;

    // --- Trauma Shake ---
    float shake_trauma_            = 0.0f;
    float shake_decay_             = 1.5f;
    uint32_t shake_seed_           = 1337u;

    godot::Transform3D evaluated_transform_;
    bool has_evaluated_once_       = false;

    [[nodiscard]] godot::Node3D *_resolve_node3d(const godot::NodePath &p_path) const;

protected:
    static void _bind_methods();

public:
    CameraRig3D() = default;
    ~CameraRig3D() override = default;

    void _enter_tree() override;
    void _exit_tree() override;

    void set_active(bool p_active);
    [[nodiscard]] bool is_active() const noexcept { return active_; }

    void set_priority(int32_t p_priority);
    [[nodiscard]] int32_t get_priority() const noexcept { return priority_; }

    void set_blend_weight(float p_weight);
    [[nodiscard]] float get_blend_weight() const noexcept { return blend_weight_; }

    void set_rig_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_rig_mode() const noexcept { return rig_mode_; }

    void set_xr_comfort_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_xr_comfort_mode() const noexcept { return xr_comfort_mode_; }

    void set_lens_profile(const godot::Ref<CameraLensProfileResource> &p_profile);
    [[nodiscard]] godot::Ref<CameraLensProfileResource> get_lens_profile() const { return lens_profile_; }

    void set_fov(float p_fov);
    [[nodiscard]] float get_fov() const noexcept { return fov_; }

    void set_near_plane(float p_near);
    [[nodiscard]] float get_near_plane() const noexcept { return near_plane_; }

    void set_far_plane(float p_far);
    [[nodiscard]] float get_far_plane() const noexcept { return far_plane_; }

    void set_follow_target_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_follow_target_path() const { return follow_target_path_; }

    void set_look_at_target_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_look_at_target_path() const { return look_at_target_path_; }

    void set_follow_offset(const godot::Vector3 &p_offset);
    [[nodiscard]] godot::Vector3 get_follow_offset() const noexcept { return follow_offset_; }

    void set_position_damping(float p_damping);
    [[nodiscard]] float get_position_damping() const noexcept { return position_damping_; }

    void set_rotation_damping(float p_damping);
    [[nodiscard]] float get_rotation_damping() const noexcept { return rotation_damping_; }

    void set_rail_spline(const godot::Ref<Spline3DResource> &p_spline);
    [[nodiscard]] godot::Ref<Spline3DResource> get_rail_spline() const { return rail_spline_; }

    void set_rail_spline_node_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_rail_spline_node_path() const { return rail_spline_node_path_; }

    void set_rail_percent(float p_percent);
    [[nodiscard]] float get_rail_percent() const noexcept { return rail_percent_; }

    void set_rail_speed(float p_speed);
    [[nodiscard]] float get_rail_speed() const noexcept { return rail_speed_; }

    void set_rail_loop(bool p_loop);
    [[nodiscard]] bool get_rail_loop() const noexcept { return rail_loop_; }

    void set_rail_use_bishop_frames(bool p_use);
    [[nodiscard]] bool get_rail_use_bishop_frames() const noexcept { return rail_use_bishop_frames_; }

    void set_rail_auto_project_follow_target(bool p_auto);
    [[nodiscard]] bool get_rail_auto_project_follow_target() const noexcept { return rail_auto_project_follow_target_; }

    void set_orbit_radius(float p_radius);
    [[nodiscard]] float get_orbit_radius() const noexcept { return orbit_radius_; }

    void set_orbit_pitch_deg(float p_pitch);
    [[nodiscard]] float get_orbit_pitch_deg() const noexcept { return orbit_pitch_deg_; }

    void set_orbit_yaw_deg(float p_yaw);
    [[nodiscard]] float get_orbit_yaw_deg() const noexcept { return orbit_yaw_deg_; }

    void set_orbit_angular_speed_deg(float p_speed);
    [[nodiscard]] float get_orbit_angular_speed_deg() const noexcept { return orbit_angular_speed_deg_; }

    void set_shake_trauma(float p_trauma);
    [[nodiscard]] float get_shake_trauma() const noexcept { return shake_trauma_; }

    void set_shake_decay(float p_decay);
    [[nodiscard]] float get_shake_decay() const noexcept { return shake_decay_; }

    void set_shake_seed(uint32_t p_seed);
    [[nodiscard]] uint32_t get_shake_seed() const noexcept { return shake_seed_; }

    /** @brief Adds clamped `[0, 1]` trauma for procedural camera shake. */
    void add_trauma(float p_amount);

    /** @brief Advances rig evaluation (rail progression, orbit, follow damping, trauma decay). */
    godot::Transform3D evaluate_rig(float p_delta);

    /** @brief Returns the last evaluated world-space `Transform3D`. */
    [[nodiscard]] godot::Transform3D get_evaluated_transform() const noexcept { return evaluated_transform_; }

    /** @brief Serializes current evaluated rig state into a 64-byte `CameraRigStatePOD`. */
    [[nodiscard]] core::CameraRigStatePOD build_rig_state_pod(bool p_is_xr_active) const noexcept;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::CameraRig3D::RigMode);
VARIANT_ENUM_CAST(ideam::godot_ext::CameraRig3D::XRComfort);
