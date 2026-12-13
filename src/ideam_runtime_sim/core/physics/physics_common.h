#pragma once

/**
 * @file physics_common.h
 * @brief Pure C++26 DOD physics PODs, enums, rope/joint constraint descriptors, and inline math helpers
 *        for `ideam_runtime_sim/core/physics/`.
 *
 * Strictly isolated from `godot_cpp` so `core/physics/` compiles cleanly under `pure_core_env`.
 * Hosts shared joint, constraint, and rope-link PODs bridging `ideam_spatial` splines (`SplineRopeLinkPOD`)
 * and runtime physics simulation without circular dependencies.
 *
 * @note Memory & ABI:
 *       - All hot POD structs enforce `alignas(64)` and are verified with
 *         `static_assert(std::is_trivially_copyable_v<...>)` and `sizeof(...) == 64`.
 */

#include "core/splines/spline_math.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

// ============================================================================
// Physics & Jolt3D Enums
// ============================================================================

/**
 * @brief Spatial boundary clamping/wrapping/bouncing behavior for `BoundaryConstraintTransformLogic`.
 */
enum class BoundaryMode : uint8_t {
    CLAMP  = 0, ///< Clamp position to boundary plane.
    WRAP   = 1, ///< Wrap position to opposite boundary plane.
    BOUNCE = 2  ///< Clamp position and invert/dampen velocity axis.
};

/**
 * @brief Target collision shape packing mode for `CollisionShapeMeshSyncTransformLogic`.
 */
enum class CollisionShapeSyncMode : uint8_t {
    CONCAVE_TRIMESH    = 0, ///< Flat face-vertex triangle soup for ConcavePolygonShape3D.
    CONVEX_POINT_CLOUD = 1, ///< Strided vertex point cloud for ConvexPolygonShape3D.
    HEIGHTMAP_GRID     = 2  ///< 2D height grid dictionary for HeightMapShape3D.
};

/**
 * @brief Target Jolt 3D collision shape update mode for `JoltConvexAndHeightmapShapeSyncTransformLogic`.
 */
enum class JoltCollisionShapeMode : uint8_t {
    CONVEX_HULL  = 0, ///< JoltConvexHullShape3D via PackedVector3Array.
    HEIGHT_FIELD = 1, ///< JoltHeightFieldShape3D via heightmap Dictionary with min/max bounds.
    STATIC_MESH  = 2  ///< Static JoltMeshShape3D via Dictionary{"faces": PackedVector3Array}.
};

/**
 * @brief Supported Jolt 3D joint motor/limit types for `JoltJointMotorAndLimitSyncTransformLogic`.
 */
enum class JoltJointMotorType : uint8_t {
    HINGE_JOINT          = 0,
    SLIDER_JOINT         = 1,
    GENERIC_6DOF_ANGULAR = 2
};

/**
 * @brief Synchronization direction between DOD buffers and Jolt3D `PhysicsServer3D`.
 */
enum class PhysicsBodySyncDirection : uint8_t {
    IMPORT_JOLT_TO_DOD = 0, ///< Pull transforms/velocities from PhysicsServer3D into DOD buffers.
    EXPORT_DOD_TO_JOLT = 1  ///< Push DOD transforms/velocities to PhysicsServer3D bodies.
};

/**
 * @brief Force/impulse application mode for `PhysicsImpulseAndForceBatchTransformLogic`.
 */
enum class PhysicsForceAppMode : uint8_t {
    CENTRAL_IMPULSE    = 0,
    CONTINUOUS_FORCE   = 1,
    TORQUE_IMPULSE     = 2,
    POSITIONED_IMPULSE = 3,
    RADIAL_BLAST_WAVE  = 4
};

/**
 * @brief Bitmask flags for `PhysicsJointConstraintPOD`.
 */
enum PhysicsJointConstraintFlags : uint32_t {
    JOINT_FLAG_NONE           = 0u,
    JOINT_FLAG_MOTOR_ENABLED  = 1u << 0,
    JOINT_FLAG_LIMIT_ENABLED  = 1u << 1,
    JOINT_FLAG_BREAKABLE      = 1u << 2,
    JOINT_FLAG_BROKEN         = 1u << 3,
    JOINT_FLAG_SPRING_ENABLED = 1u << 4
};

// ============================================================================
// Cache-Aligned 64-Byte Physics PODs
// ============================================================================

/**
 * @brief Contiguous rigid-body snapshot and collision metadata record (`alignas(64)`, 64 bytes).
 */
struct alignas(64) PhysicsBodyStatePOD {
    uint64_t body_rid         = 0ULL;  ///< Packed PhysicsServer3D body RID.
    uint32_t collision_layer  = 1u;    ///< 32-bit collision layer bitmask.
    uint32_t collision_mask   = 1u;    ///< 32-bit collision mask bitmask.
    glm::vec3 position{0.0f};          ///< World-space center/origin position (m).
    float mass                = 1.0f;  ///< Rigid-body mass (kg).
    glm::vec3 linear_velocity{0.0f};   ///< World-space linear velocity (m/s).
    float inertia             = 0.4f;  ///< Effective scalar moment of inertia (kg*m^2).
    glm::vec3 angular_velocity{0.0f};  ///< World-space angular velocity (rad/s).
    uint32_t flags            = 0u;    ///< State bitflags (e.g., awake/sleeping).
};
static_assert(sizeof(PhysicsBodyStatePOD) == 64, "PhysicsBodyStatePOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<PhysicsBodyStatePOD>, "PhysicsBodyStatePOD must be trivially copyable.");

/**
 * @brief Contiguous Jolt3D joint motor, limit, spring, and breakable strain record (`alignas(64)`, 64 bytes).
 */
struct alignas(64) PhysicsJointConstraintPOD {
    uint64_t joint_rid           = 0ULL; ///< Packed PhysicsServer3D joint RID.
    uint64_t body_a_rid          = 0ULL; ///< Packed body A RID.
    uint64_t body_b_rid          = 0ULL; ///< Packed body B RID.
    float target_velocity        = 0.0f; ///< Motor target velocity (rad/s or m/s).
    float max_impulse            = 0.0f; ///< Motor impulse/force limit.
    float lower_limit            = 0.0f; ///< Lower angular/linear limit.
    float upper_limit            = 0.0f; ///< Upper angular/linear limit.
    float break_threshold        = 0.0f; ///< Strain threshold above which joint clears (> 0 enables).
    float applied_strain         = 0.0f; ///< Current accumulated joint strain.
    float stiffness              = 120.0f; ///< Spring stiffness coefficient.
    float damping                = 10.0f;  ///< Spring/joint damping coefficient.
    uint32_t flags               = JOINT_FLAG_NONE; ///< Bitmask of `PhysicsJointConstraintFlags`.
    JoltJointMotorType joint_type = JoltJointMotorType::HINGE_JOINT;
    uint8_t reserved[3]          = {0};
};
static_assert(sizeof(PhysicsJointConstraintPOD) == 64, "PhysicsJointConstraintPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<PhysicsJointConstraintPOD>, "PhysicsJointConstraintPOD must be trivially copyable.");

/**
 * @brief Neutral Tier 2 rope/hinge link POD bridging `ideam_spatial` `SplineRopeLinkPOD`
 *        and XPBD/Jolt chain solvers without circular includes (`alignas(64)`, 64 bytes).
 */
struct alignas(64) PhysicsRopeConstraintPOD {
    glm::vec3 position{0.0f};      ///< World/local rope node position (m).
    float rest_length  = 0.25f;    ///< Segment rest length to next link (m).
    glm::vec3 velocity{0.0f};      ///< Node velocity (m/s).
    float inv_mass     = 1.0f;     ///< Inverse mass (`0.0` pins the node).
    uint64_t body_rid  = 0ULL;     ///< Optional PhysicsServer3D body RID.
    uint64_t joint_rid = 0ULL;     ///< Optional PhysicsServer3D joint RID.
    float compliance   = 0.0f;     ///< XPBD distance constraint compliance (m/N).
    float damping      = 0.02f;    ///< Per-step velocity damping factor in `[0, 1]`.
    uint32_t spline_slot = 0u;     ///< Owning spline header slot index.
    uint32_t link_index  = 0u;     ///< Zero-based link index along the rope chain.
};
static_assert(sizeof(PhysicsRopeConstraintPOD) == 64, "PhysicsRopeConstraintPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<PhysicsRopeConstraintPOD>, "PhysicsRopeConstraintPOD must be trivially copyable.");

/**
 * @brief Raycast/shapecast hit result POD (`alignas(64)`, 64 bytes).
 */
struct alignas(64) PhysicsRaycastHitPOD {
    glm::vec3 hit_position{0.0f};            ///< World-space impact position (or ray end on miss).
    float hit_distance          = 0.0f;      ///< Distance from ray origin to impact point.
    glm::vec3 hit_normal{0.0f, 1.0f, 0.0f};  ///< World-space impact surface normal.
    uint32_t did_hit            = 0u;        ///< Non-zero when intersection occurred.
    int64_t collider_id         = 0;         ///< Godot ObjectID of hit collider.
    uint64_t collider_rid       = 0ULL;      ///< PhysicsServer3D RID of hit collider.
    uint32_t shape_index        = 0u;        ///< Shape index on collider.
    uint32_t reserved[3]        = {0};
};
static_assert(sizeof(PhysicsRaycastHitPOD) == 64, "PhysicsRaycastHitPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<PhysicsRaycastHitPOD>, "PhysicsRaycastHitPOD must be trivially copyable.");

/**
 * @brief Parameter block for one XPBD vertex soft-body solver pass (`alignas(64)`, 64 bytes).
 */
struct alignas(64) XPBDSoftBodyParamsPOD {
    glm::vec3 gravity{0.0f, -9.81f, 0.0f};   ///< External acceleration vector (m/s^2).
    float edge_compliance          = 0.0001f; ///< Inverse stiffness compliance alpha (m/N).
    float shape_matching_stiffness = 0.15f;   ///< Rest-pose shape restoration blend in `[0, 1]`.
    float volume_pressure          = 0.0f;    ///< Radial internal overpressure impulse.
    float velocity_damping         = 0.02f;   ///< Per-step velocity damping factor in `[0, 1]`.
    float dt                       = 1.0f / 60.0f; ///< Simulation timestep (seconds).
    int32_t solver_iterations      = 4;       ///< Gauss-Seidel constraint projection sub-steps.
    uint8_t reserved[28]           = {0};
};
static_assert(sizeof(XPBDSoftBodyParamsPOD) == 64, "XPBDSoftBodyParamsPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<XPBDSoftBodyParamsPOD>, "XPBDSoftBodyParamsPOD must be trivially copyable.");

// ============================================================================
// Pure C++26 Inline Conversion & Math Helpers
// ============================================================================

/**
 * @brief Converts a `SplineRopeLinkPOD` from `ideam_spatial` into a Tier 2 `PhysicsRopeConstraintPOD`.
 */
[[nodiscard]] inline PhysicsRopeConstraintPOD make_rope_constraint_from_spline_link(
    const SplineRopeLinkPOD &p_link,
    float p_inv_mass = 1.0f,
    float p_compliance = 0.0f,
    float p_damping = 0.02f
) noexcept {
    PhysicsRopeConstraintPOD out{};
    out.position    = p_link.position;
    out.rest_length = std::max(1e-4f, p_link.rest_length);
    out.inv_mass    = std::max(0.0f, p_inv_mass);
    out.body_rid    = p_link.body_rid;
    out.compliance  = std::max(0.0f, p_compliance);
    out.damping     = std::clamp(p_damping, 0.0f, 1.0f);
    out.spline_slot = p_link.spline_slot;
    out.link_index  = p_link.link_index;
    return out;
}

/**
 * @brief Converts a Tier 2 `PhysicsRopeConstraintPOD` back into a `SplineRopeLinkPOD` for spline sync.
 */
[[nodiscard]] inline SplineRopeLinkPOD to_spline_rope_link(
    const PhysicsRopeConstraintPOD &p_rope
) noexcept {
    SplineRopeLinkPOD out{};
    out.position    = p_rope.position;
    out.rest_length = p_rope.rest_length;
    out.body_rid    = p_rope.body_rid;
    out.spline_slot = p_rope.spline_slot;
    out.link_index  = p_rope.link_index;
    return out;
}

/**
 * @brief Evaluates translational + rotational kinetic energy `0.5 * m * |v|^2 + 0.5 * I * |w|^2`.
 */
[[nodiscard]] inline float compute_rigid_body_kinetic_energy(
    const glm::vec3 &p_lin_vel,
    const glm::vec3 &p_ang_vel,
    float p_mass,
    float p_inertia
) noexcept {
    const float m = std::max(0.0f, p_mass);
    const float i = std::max(0.0f, p_inertia);
    return 0.5f * m * glm::dot(p_lin_vel, p_lin_vel)
         + 0.5f * i * glm::dot(p_ang_vel, p_ang_vel);
}

/**
 * @brief Computes a quadratic-falloff radial blast impulse vector with upward lift bias.
 * @return Zero vector when `p_body_pos` is outside `p_blast_radius` or `p_blast_radius <= 1e-4f`.
 */
[[nodiscard]] inline glm::vec3 compute_radial_blast_impulse(
    const glm::vec3 &p_body_pos,
    const glm::vec3 &p_blast_origin,
    float p_blast_radius,
    float p_peak_impulse,
    float p_upward_bias
) noexcept {
    if (p_blast_radius <= 1e-4f) {
        return glm::vec3(0.0f);
    }
    const glm::vec3 rel = p_body_pos - p_blast_origin;
    const float dist = glm::length(rel);
    if (dist >= p_blast_radius) {
        return glm::vec3(0.0f);
    }

    const float u = 1.0f - (dist / p_blast_radius);
    const float falloff = u * u;
    glm::vec3 dir = (dist > 1e-5f) ? (rel / dist) : glm::vec3(0.0f, 1.0f, 0.0f);
    dir += glm::vec3(0.0f, p_upward_bias, 0.0f);
    const float dir_len = glm::length(dir);
    dir = (dir_len > 1e-6f) ? (dir / dir_len) : glm::vec3(0.0f, 1.0f, 0.0f);
    return dir * (p_peak_impulse * falloff);
}

/**
 * @brief Hashes a 3D world position into a broadphase spatial cell / island partition ID.
 */
[[nodiscard]] inline int64_t hash_spatial_island_cell(
    const glm::vec3 &p_pos,
    float p_cell_size
) noexcept {
    const float inv_cell = 1.0f / std::max(1e-3f, p_cell_size);
    const int64_t cx = static_cast<int64_t>(std::floor(p_pos.x * inv_cell));
    const int64_t cy = static_cast<int64_t>(std::floor(p_pos.y * inv_cell));
    const int64_t cz = static_cast<int64_t>(std::floor(p_pos.z * inv_cell));
    return (cx * 73856093LL) ^ (cy * 19349663LL) ^ (cz * 83492791LL);
}

/**
 * @brief Resolves a single axis coordinate against `[p_min, p_max]` under `p_mode`.
 */
[[nodiscard]] inline float resolve_boundary_axis(
    float p_val,
    float p_min,
    float p_max,
    BoundaryMode p_mode,
    float p_bounce_dampening,
    float *p_inout_vel,
    bool &r_modified
) noexcept {
    if (p_val < p_min) {
        r_modified = true;
        if (p_mode == BoundaryMode::WRAP) {
            return p_max;
        }
        if (p_mode == BoundaryMode::BOUNCE && p_inout_vel) {
            *p_inout_vel *= -p_bounce_dampening;
        }
        return p_min;
    }
    if (p_val > p_max) {
        r_modified = true;
        if (p_mode == BoundaryMode::WRAP) {
            return p_min;
        }
        if (p_mode == BoundaryMode::BOUNCE && p_inout_vel) {
            *p_inout_vel *= -p_bounce_dampening;
        }
        return p_max;
    }
    return p_val;
}

} // namespace ideam::core
