#pragma once

/**
 * @file animation_ops.h
 * @brief Coarse `IDEAM_SPATIAL_API` kinematics, spring-bone, and PD-control kernels for
 *        `ideam_spatial/core/animation/`.
 *
 * Pure C++26 DOD implementation compiled under `pure_core_env` with zero `godot_cpp`
 * dependencies and zero inner-loop heap allocations.
 */

#include "export.h"
#include "core/animation/animation_common.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>

namespace ideam::core::animation {

/**
 * @brief Solves an analytical Law-of-Cosines two-bone IK limb with pole-vector alignment,
 *        axial twist, and exponential soft-reach damping near full extension.
 *
 * @param p_root_pos World/local root joint position.
 * @param p_mid_pos Current mid (knee/elbow) joint position.
 * @param p_tip_pos Current tip (ankle/wrist) joint position.
 * @param p_target_pos Desired effector target position.
 * @param p_pole_pos Pole vector target position determining the bend plane.
 * @param p_upper_len Optional upper segment override (`<= 0` measures `|p_mid_pos - p_root_pos|`).
 * @param p_lower_len Optional lower segment override (`<= 0` measures `|p_tip_pos - p_mid_pos|`).
 * @param p_soft_reach_ratio Fraction `[0.5, 1.0]` of `(L1 + L2)` where soft-reach damping begins.
 * @param p_ik_weight Final pose blend factor `[0.0, 1.0]`.
 * @param p_twist_angle_rad Axial twist rotation around `target - root` axis in radians.
 * @return Solved `TwoBoneIKResultPOD` containing blended positions and shortest-arc rotations.
 */
[[nodiscard]] IDEAM_SPATIAL_API TwoBoneIKResultPOD solve_two_bone_ik(
    const glm::vec3 &p_root_pos,
    const glm::vec3 &p_mid_pos,
    const glm::vec3 &p_tip_pos,
    const glm::vec3 &p_target_pos,
    const glm::vec3 &p_pole_pos,
    float p_upper_len,
    float p_lower_len,
    float p_soft_reach_ratio,
    float p_ik_weight,
    float p_twist_angle_rad
) noexcept;

/**
 * @brief Runs iterative FABRIK Backward/Forward reaching passes in caller-owned scratch arrays.
 *
 * @param p_inout_positions Contiguous working joint positions buffer of length `>= p_joint_count`.
 * @param p_segment_lengths Precomputed positive rest bone lengths of length `>= p_joint_count - 1`.
 * @param p_joint_count Number of joints in the chain (`>= 2`).
 * @param p_target_pos Desired chain tip target position.
 * @param p_tolerance Convergence squared-distance threshold sqrt (meters).
 * @param p_max_cone_angle_cos Cosine of maximum bone-to-bone cone deviation (`<= -0.9999` disables cone clamping).
 * @param p_max_iterations Iteration budget cap `[1, 256]`.
 * @param p_lock_root Pin joint `0` to its initial root position when `true`.
 */
IDEAM_SPATIAL_API void solve_fabrik_chain(
    glm::vec3 *p_inout_positions,
    const float *p_segment_lengths,
    int32_t p_joint_count,
    const glm::vec3 &p_target_pos,
    float p_tolerance,
    float p_max_cone_angle_cos,
    uint16_t p_max_iterations,
    bool p_lock_root
) noexcept;

/**
 * @brief Integrates one secondary-motion spring-bone tip over `p_params.dt` with spherical collider
 *        pushout, conical rest-angle clamping, and inextensible parent distance enforcement.
 *
 * @param p_inout_tip_pos Current -> integrated tip position.
 * @param p_inout_velocity Current -> derived post-constraint tip velocity.
 * @param p_rest_tip_pos Rest target position in the solver's frame.
 * @param p_parent_pos Parent joint position (read only when `p_params.has_parent != 0`).
 * @param p_params Spring stiffness, damping, rest length, cone cosine, tip radius, and timestep.
 * @param p_colliders Optional array of `(center.xyz, radius.w)` sphere colliders.
 * @param p_collider_count Number of entries in `p_colliders`.
 */
IDEAM_SPATIAL_API void step_spring_bone(
    glm::vec3 &p_inout_tip_pos,
    glm::vec3 &p_inout_velocity,
    const glm::vec3 &p_rest_tip_pos,
    const glm::vec3 &p_parent_pos,
    const SpringBoneParamsPOD &p_params,
    const glm::vec4 *p_colliders,
    int32_t p_collider_count
) noexcept;

/**
 * @brief Computes clamped Proportional-Derivative linear forces & angular torques and advances
 *        active ragdoll pose/velocity channels (or outputs clamped impulses for PhysicsServer3D).
 *
 * @param p_inout_pos Current -> updated position (nullable if translation PD disabled).
 * @param p_tgt_pos Target kinematic position (nullable if translation PD disabled).
 * @param p_inout_lin_vel Current -> updated linear velocity (nullable; falls back to position lerp).
 * @param p_inout_rot Current -> updated quaternion (nullable if rotation PD disabled).
 * @param p_tgt_rot Target kinematic quaternion (nullable if rotation PD disabled).
 * @param p_inout_ang_vel Current -> updated angular velocity (nullable).
 * @param p_cfg Per-bone PD gain/clamp configuration (`is_active == 0` is a fast no-op).
 * @param p_dt Clamped simulation timestep (`seconds > 0`).
 * @param p_out_linear_force Optional output clamped linear PD force `(N)`.
 * @param p_out_angular_torque Optional output clamped angular PD torque `(N*m)`.
 */
IDEAM_SPATIAL_API void evaluate_pd_synchronizer_step(
    glm::vec3 *p_inout_pos,
    const glm::vec3 *p_tgt_pos,
    glm::vec3 *p_inout_lin_vel,
    glm::quat *p_inout_rot,
    const glm::quat *p_tgt_rot,
    glm::vec3 *p_inout_ang_vel,
    const PhysicalAnimatorSyncPod &p_cfg,
    float p_dt,
    glm::vec3 *p_out_linear_force = nullptr,
    glm::vec3 *p_out_angular_torque = nullptr
) noexcept;

} // namespace ideam::core::animation
