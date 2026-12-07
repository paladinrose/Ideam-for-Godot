#pragma once

/**
 * @file animation_rig_bridge.h
 * @brief Coarse `IDEAM_SPATIAL_API` Godot bridge exposing pure-C++26 animation kinematics,
 *        spring-bone simulation, Euler constraints, and PD ragdoll sync to GDScript and Tier 2/3 packs.
 */

#include "export.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/quaternion.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Shared GDScript / C++ bridge over `ideam_spatial/core/animation/` DOD solvers.
 */
class IDEAM_SPATIAL_API AnimationRigBridge : public godot::RefCounted {
    GDCLASS(AnimationRigBridge, godot::RefCounted)

protected:
    static void _bind_methods();

public:
    enum OmniAxisConst : int64_t {
        OMNI_AXIS_NONE = 0,
        OMNI_AXIS_X    = 1,
        OMNI_AXIS_Y    = 2,
        OMNI_AXIS_Z    = 4,
        OMNI_AXIS_ALL  = 7
    };

    enum BridgeModeConst : int64_t {
        BRIDGE_MODE_IMPORT_REST            = 0,
        BRIDGE_MODE_IMPORT_POSE            = 1,
        BRIDGE_MODE_COMMIT_LOCAL_POSE      = 2,
        BRIDGE_MODE_COMMIT_GLOBAL_OVERRIDE = 3
    };

    AnimationRigBridge() = default;
    ~AnimationRigBridge() override = default;

    /**
     * @brief Solves an analytical two-bone limb IK query and returns solved positions & rotations.
     */
    [[nodiscard]] static godot::Dictionary solve_two_bone_ik(
        const godot::Vector3 &p_root_pos,
        const godot::Vector3 &p_mid_pos,
        const godot::Vector3 &p_tip_pos,
        const godot::Vector3 &p_target_pos,
        const godot::Vector3 &p_pole_pos,
        float p_upper_len = 0.0f,
        float p_lower_len = 0.0f,
        float p_soft_reach_ratio = 0.95f,
        float p_ik_weight = 1.0f,
        float p_twist_angle_rad = 0.0f
    );

    /**
     * @brief Runs an iterative FABRIK chain solve over `p_joint_positions` toward `p_target_pos`.
     */
    [[nodiscard]] static godot::PackedVector3Array solve_fabrik_chain(
        const godot::PackedVector3Array &p_joint_positions,
        const godot::Vector3 &p_target_pos,
        float p_tolerance = 0.001f,
        float p_max_cone_angle_cos = -1.0f,
        int64_t p_max_iterations = 10,
        bool p_lock_root = true
    );

    /**
     * @brief Steps one spring-bone secondary motion tip over `p_dt`.
     */
    [[nodiscard]] static godot::Dictionary step_spring_bone(
        const godot::Vector3 &p_tip_pos,
        const godot::Vector3 &p_velocity,
        const godot::Vector3 &p_rest_tip_pos,
        const godot::Vector3 &p_parent_pos,
        float p_dt,
        float p_stiffness = 120.0f,
        float p_damping = 12.0f,
        float p_bone_length = 0.25f,
        float p_max_angle_cos = 0.70710678f,
        float p_tip_radius = 0.05f,
        const godot::Vector3 &p_external_force = godot::Vector3(0.0f, -9.81f, 0.0f),
        bool p_has_parent = true
    );

    /**
     * @brief Evaluates selective per-axis YXZ Euler constraint blending between two quaternions.
     */
    [[nodiscard]] static godot::Quaternion evaluate_omni_rotation_constraint(
        const godot::Quaternion &p_source_rot,
        const godot::Quaternion &p_target_rot,
        const godot::Vector3 &p_angle_offset_deg,
        int64_t p_axis_bind_mask = OMNI_AXIS_ALL,
        int64_t p_axis_invert_mask = OMNI_AXIS_NONE,
        float p_blend_weight = 1.0f
    );

    /**
     * @brief Computes a single-bone Proportional-Derivative force/torque step and integrated pose.
     */
    [[nodiscard]] static godot::Dictionary evaluate_pd_synchronizer_step(
        const godot::Vector3 &p_cur_pos,
        const godot::Vector3 &p_target_pos,
        const godot::Vector3 &p_lin_vel,
        const godot::Quaternion &p_cur_rot,
        const godot::Quaternion &p_target_rot,
        const godot::Vector3 &p_ang_vel,
        float p_dt,
        float p_pos_spring = 800.0f,
        float p_pos_damper = 45.0f,
        float p_pos_max_force = 2500.0f,
        float p_rot_spring = 400.0f,
        float p_rot_damper = 25.0f,
        float p_rot_max_torque = 1200.0f,
        float p_blend_weight = 1.0f
    );

    /**
     * @brief Evaluates hierarchical Forward Kinematics across parent-indexed local bone arrays.
     */
    [[nodiscard]] static godot::Dictionary evaluate_forward_kinematics(
        const godot::PackedInt32Array &p_parent_indices,
        const godot::PackedVector3Array &p_local_positions,
        const godot::Array &p_local_rotations,
        const godot::PackedVector3Array &p_local_scales = godot::PackedVector3Array(),
        const godot::Vector3 &p_root_offset = godot::Vector3()
    );
};

} // namespace ideam::godot_ext
