#pragma once

/**
 * @file animation_common.h
 * @brief Pure C++26 DOD animation PODs, enums, constraint payloads, and inline math helpers
 *        for `ideam_spatial/core/animation/`.
 *
 * Strictly isolated from `godot_cpp` so `core/animation/` compiles cleanly under `pure_core_env`
 * and breaks the legacy `tasks <-> characters` circular dependency by hoisting rotation
 * constraint and physical animator PD sync PODs into Tier 1 (`ideam_spatial`).
 *
 * @note Memory & ABI:
 *       - Hot POD types enforce `alignas(16)` or `alignas(64)` and are verified with
 *         `static_assert(std::is_trivially_copyable_v<...>)` and exact `sizeof` checks.
 *       - Quaternion fields stored in `glm::quat` follow GLM's `(w, x, y, z)` constructor order,
 *         whereas serialized float4 buffers `(x, y, z, w)` match `godot::Vector4` / GPU SSBO layout.
 */

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <type_traits>

namespace ideam::core {

// ============================================================================
// Hoisted Cycle-Break Constraint & PD Sync PODs (legacy core/characters/)
// ============================================================================

/**
 * @brief Axis bitmask flags for per-axis Euler orientation constraints (`OmniRotationConstraintPod`).
 */
enum OmniRotationAxisFlags : uint8_t {
    OMNI_AXIS_NONE = 0u,
    OMNI_AXIS_X    = 1u << 0,
    OMNI_AXIS_Y    = 1u << 1,
    OMNI_AXIS_Z    = 1u << 2,
    OMNI_AXIS_ALL  = OMNI_AXIS_X | OMNI_AXIS_Y | OMNI_AXIS_Z
};

/**
 * @brief Per-bone Euler axis bind/invert/offset constraint descriptor (`alignas(16)`, 32 bytes).
 */
struct alignas(16) OmniRotationConstraintPod {
    uint32_t source_bone_index = 0;
    uint32_t target_bone_index = 0;
    glm::vec3 angle_offset_deg{0.0f};
    float blend_weight         = 1.0f;
    uint8_t axis_bind_mask     = OMNI_AXIS_ALL;
    uint8_t axis_invert_mask   = OMNI_AXIS_NONE;
    uint8_t is_local           = 1u;
    uint8_t reserved[5]        = {0};
};
static_assert(sizeof(OmniRotationConstraintPod) == 32, "OmniRotationConstraintPod must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<OmniRotationConstraintPod>, "OmniRotationConstraintPod must be trivially copyable.");

/**
 * @brief Per-bone Proportional-Derivative (PD) active-ragdoll drive descriptor (`alignas(64)`, 64 bytes).
 */
struct alignas(64) PhysicalAnimatorSyncPod {
    uint32_t bone_index        = 0;
    uint32_t body_rid_slot     = 0;
    float position_spring      = 800.0f;
    float position_damper      = 45.0f;
    float position_min_force   = 0.0f;
    float position_max_force   = 2500.0f;
    float rotation_spring      = 400.0f;
    float rotation_damper      = 25.0f;
    float rotation_min_torque  = 0.0f;
    float rotation_max_torque  = 1200.0f;
    float blend_weight         = 1.0f;
    uint8_t is_active          = 1u;
    uint8_t reserved[19]       = {0};
};
static_assert(sizeof(PhysicalAnimatorSyncPod) == 64, "PhysicalAnimatorSyncPod must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<PhysicalAnimatorSyncPod>, "PhysicalAnimatorSyncPod must be trivially copyable.");

// ============================================================================
// Animation & Rigging DOD PODs / Enums
// ============================================================================

/**
 * @brief Synchronization direction for `SkeletonPoseBridgeTransformLogic`.
 */
enum class SkeletonBridgeMode : uint8_t {
    IMPORT_REST            = 0, ///< Import rest-pose transforms & parent indices from Skeleton3D.
    IMPORT_POSE            = 1, ///< Import current animated local/global bone poses into DOD buffers.
    COMMIT_LOCAL_POSE      = 2, ///< Commit solved DOD local poses back to Skeleton3D / RenderingServer.
    COMMIT_GLOBAL_OVERRIDE = 3  ///< Commit solved DOD global pose overrides back to Skeleton3D / RenderingServer.
};

/**
 * @brief Solved output payload for an analytical two-bone limb IK query (`alignas(64)`, 64 bytes).
 */
struct alignas(64) TwoBoneIKResultPOD {
    glm::vec3 mid_pos{0.0f};
    float solved_distance      = 0.0f;
    glm::vec3 tip_pos{0.0f};
    uint32_t is_valid          = 0u;
    glm::vec4 root_rot_xyzw{0.0f, 0.0f, 0.0f, 1.0f};
    glm::vec4 mid_rot_xyzw{0.0f, 0.0f, 0.0f, 1.0f};
};
static_assert(sizeof(TwoBoneIKResultPOD) == 64, "TwoBoneIKResultPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<TwoBoneIKResultPOD>, "TwoBoneIKResultPOD must be trivially copyable.");

/**
 * @brief Compact 4-bone vertex skinning influence tuple (`alignas(16)`, 32 bytes).
 */
struct alignas(16) BoneInfluence4POD {
    int32_t bone_indices[4] = {-1, -1, -1, -1};
    float bone_weights[4]   = {0.0f, 0.0f, 0.0f, 0.0f};
};
static_assert(sizeof(BoneInfluence4POD) == 32, "BoneInfluence4POD must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<BoneInfluence4POD>, "BoneInfluence4POD must be trivially copyable.");

/**
 * @brief Parameter block for one spring-bone integration step (`alignas(64)`, 64 bytes).
 */
struct alignas(64) SpringBoneParamsPOD {
    glm::vec3 external_force{0.0f, -9.81f, 0.0f};
    float stiffness            = 120.0f;
    float damping              = 12.0f;
    float bone_length          = 0.25f;
    float max_angle_cos        = 0.70710678f;
    float tip_radius           = 0.05f;
    float dt                   = 1.0f / 60.0f;
    float min_bone_length      = 1e-4f;
    uint8_t has_parent         = 0u;
    uint8_t reserved[23]       = {0};
};
static_assert(sizeof(SpringBoneParamsPOD) == 64, "SpringBoneParamsPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<SpringBoneParamsPOD>, "SpringBoneParamsPOD must be trivially copyable.");

// ============================================================================
// Pure C++26 Inline Quaternion / Euler / Vector Math Helpers
// ============================================================================

/**
 * @brief Safe vector normalization returning `p_fallback` when length squared is degenerate.
 */
[[nodiscard]] inline glm::vec3 safe_normalize_vec3(
    const glm::vec3 &p_v,
    const glm::vec3 &p_fallback = glm::vec3(0.0f, 1.0f, 0.0f)
) noexcept {
    const float len_sq = glm::dot(p_v, p_v);
    if (len_sq > 1e-12f) {
        return p_v * (1.0f / std::sqrt(len_sq));
    }
    return p_fallback;
}

/**
 * @brief Clamps vector magnitude cleanly into `[p_min_mag, max(p_min_mag, p_max_mag)]`.
 */
[[nodiscard]] inline glm::vec3 clamp_vec3_magnitude(
    const glm::vec3 &p_v,
    float p_min_mag,
    float p_max_mag
) noexcept {
    const float len = glm::length(p_v);
    if (len < 1e-6f) {
        return glm::vec3(0.0f);
    }
    const float hi = std::max(p_min_mag, p_max_mag);
    const float clamped = std::clamp(len, p_min_mag, hi);
    return (p_v / len) * clamped;
}

/**
 * @brief Computes shortest-arc unit quaternion rotating normalized direction `p_from` onto `p_to`.
 */
[[nodiscard]] inline glm::quat shortest_arc_quat(
    const glm::vec3 &p_from,
    const glm::vec3 &p_to
) noexcept {
    const glm::vec3 f = safe_normalize_vec3(p_from, glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::vec3 t = safe_normalize_vec3(p_to, f);
    const float d = std::clamp(glm::dot(f, t), -1.0f, 1.0f);
    if (d >= 0.999999f) {
        return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    }
    if (d <= -0.999999f) {
        glm::vec3 axis = glm::cross(glm::vec3(1.0f, 0.0f, 0.0f), f);
        if (glm::dot(axis, axis) < 1e-6f) {
            axis = glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), f);
        }
        axis = safe_normalize_vec3(axis, glm::vec3(0.0f, 1.0f, 0.0f));
        return glm::quat(0.0f, axis.x, axis.y, axis.z);
    }
    const glm::vec3 c = glm::cross(f, t);
    const float s = std::sqrt((1.0f + d) * 2.0f);
    const float inv_s = 1.0f / std::max(s, 1e-6f);
    return glm::normalize(glm::quat(s * 0.5f, c.x * inv_s, c.y * inv_s, c.z * inv_s));
}

/**
 * @brief Decomposes a quaternion into Godot-parity YXZ Euler angles in radians `(x=pitch, y=yaw, z=roll)`.
 */
[[nodiscard]] inline glm::vec3 quat_to_euler_yxz_rad(const glm::quat &p_q) noexcept {
    const glm::quat nq = glm::normalize(p_q);
    const glm::mat3 m = glm::mat3_cast(nq);
    const float m21 = m[2][1];

    glm::vec3 euler{0.0f};
    if (m21 < 0.99999f) {
        if (m21 > -0.99999f) {
            euler.x = std::asin(-m21);
            euler.y = std::atan2(m[2][0], m[2][2]);
            euler.z = std::atan2(m[0][1], m[1][1]);
        } else {
            euler.x = std::numbers::pi_v<float> * 0.5f;
            euler.y = std::atan2(-m[0][2], m[0][0]);
            euler.z = 0.0f;
        }
    } else {
        euler.x = -std::numbers::pi_v<float> * 0.5f;
        euler.y = std::atan2(-m[0][2], m[0][0]);
        euler.z = 0.0f;
    }
    return euler;
}

/**
 * @brief Constructs a unit quaternion from Godot-parity YXZ Euler angles in radians `(x=pitch, y=yaw, z=roll)`.
 */
[[nodiscard]] inline glm::quat quat_from_euler_yxz_rad(const glm::vec3 &p_euler_rad) noexcept {
    const float half_x = p_euler_rad.x * 0.5f;
    const float half_y = p_euler_rad.y * 0.5f;
    const float half_z = p_euler_rad.z * 0.5f;

    const glm::quat qx(std::cos(half_x), std::sin(half_x), 0.0f, 0.0f);
    const glm::quat qy(std::cos(half_y), 0.0f, std::sin(half_y), 0.0f);
    const glm::quat qz(std::cos(half_z), 0.0f, 0.0f, std::sin(half_z));
    return glm::normalize(qy * qx * qz);
}

/**
 * @brief Evaluates selective per-axis Euler bind/invert/offset blend between source and target Euler vectors.
 */
[[nodiscard]] inline glm::vec3 evaluate_omni_euler_rad(
    const glm::vec3 &p_src_euler_rad,
    const glm::vec3 &p_dst_euler_rad,
    const glm::vec3 &p_offset_deg,
    uint8_t p_bind_mask,
    uint8_t p_invert_mask,
    float p_weight
) noexcept {
    constexpr float DEG_TO_RAD = std::numbers::pi_v<float> / 180.0f;
    const glm::vec3 offset_rad = p_offset_deg * DEG_TO_RAD;

    glm::vec3 target_euler = p_dst_euler_rad;
    if ((p_bind_mask & OMNI_AXIS_X) != 0u) {
        const float sign_x = ((p_invert_mask & OMNI_AXIS_X) != 0u) ? -1.0f : 1.0f;
        target_euler.x = p_src_euler_rad.x * sign_x + offset_rad.x;
    }
    if ((p_bind_mask & OMNI_AXIS_Y) != 0u) {
        const float sign_y = ((p_invert_mask & OMNI_AXIS_Y) != 0u) ? -1.0f : 1.0f;
        target_euler.y = p_src_euler_rad.y * sign_y + offset_rad.y;
    }
    if ((p_bind_mask & OMNI_AXIS_Z) != 0u) {
        const float sign_z = ((p_invert_mask & OMNI_AXIS_Z) != 0u) ? -1.0f : 1.0f;
        target_euler.z = p_src_euler_rad.z * sign_z + offset_rad.z;
    }

    const float w = std::clamp(p_weight, 0.0f, 1.0f);
    return glm::mix(p_dst_euler_rad, target_euler, w);
}

} // namespace ideam::core
