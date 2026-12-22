#pragma once

/**
 * @file physics_sim_bridge.h
 * @brief Coarse `IDEAM_RUNTIME_SIM_API` Godot bridge exposing pure-C++26 XPBD soft-body,
 *        rope-chain constraint, spatial boundary, radial blast, kinetic energy, and
 *        broadphase island hashing helpers to GDScript and downstream Tier 3 packs.
 */

#include "export.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Shared GDScript / C++ bridge over `ideam_runtime_sim/core/physics/` DOD solvers.
 */
class IDEAM_RUNTIME_SIM_API PhysicsSimBridge : public godot::RefCounted {
    GDCLASS(PhysicsSimBridge, godot::RefCounted)

protected:
    static void _bind_methods();

public:
    enum BoundaryModeConst : int64_t {
        BOUNDARY_CLAMP  = 0,
        BOUNDARY_WRAP   = 1,
        BOUNDARY_BOUNCE = 2
    };

    enum CollisionShapeSyncModeConst : int64_t {
        SHAPE_SYNC_CONCAVE_TRIMESH    = 0,
        SHAPE_SYNC_CONVEX_POINT_CLOUD = 1,
        SHAPE_SYNC_HEIGHTMAP_GRID     = 2
    };

    enum JoltCollisionShapeModeConst : int64_t {
        JOLT_SHAPE_CONVEX_HULL  = 0,
        JOLT_SHAPE_HEIGHT_FIELD = 1,
        JOLT_SHAPE_STATIC_MESH  = 2
    };

    enum JoltJointMotorTypeConst : int64_t {
        JOLT_JOINT_HINGE              = 0,
        JOLT_JOINT_SLIDER             = 1,
        JOLT_JOINT_GENERIC_6DOF_ANGULAR = 2
    };

    enum PhysicsBodySyncDirConst : int64_t {
        BODY_SYNC_IMPORT_JOLT_TO_DOD = 0,
        BODY_SYNC_EXPORT_DOD_TO_JOLT = 1
    };

    enum PhysicsForceAppModeConst : int64_t {
        FORCE_CENTRAL_IMPULSE    = 0,
        FORCE_CONTINUOUS_FORCE   = 1,
        FORCE_TORQUE_IMPULSE     = 2,
        FORCE_POSITIONED_IMPULSE = 3,
        FORCE_RADIAL_BLAST_WAVE  = 4
    };

    enum JointConstraintFlagConst : int64_t {
        JOINT_FLAG_NONE           = 0,
        JOINT_FLAG_MOTOR_ENABLED  = 1,
        JOINT_FLAG_LIMIT_ENABLED  = 2,
        JOINT_FLAG_BREAKABLE      = 4,
        JOINT_FLAG_BROKEN         = 8,
        JOINT_FLAG_SPRING_ENABLED = 16
    };

    PhysicsSimBridge() = default;
    ~PhysicsSimBridge() override = default;

    /**
     * @brief Advances an XPBD vertex soft-body mesh by one simulation step.
     */
    [[nodiscard]] static godot::Dictionary step_xpbd_soft_body(
        const godot::PackedVector3Array &p_positions,
        const godot::PackedVector3Array &p_velocities,
        const godot::PackedVector3Array &p_rest_positions,
        const godot::PackedInt32Array &p_triangle_indices,
        float p_dt,
        const godot::Vector3 &p_gravity = godot::Vector3(0.0f, -9.81f, 0.0f),
        float p_edge_compliance = 0.0001f,
        float p_shape_matching_stiffness = 0.15f,
        float p_volume_pressure = 0.0f,
        float p_velocity_damping = 0.02f,
        int64_t p_solver_iterations = 4
    );

    /**
     * @brief Solves an open XPBD distance-constrained rope chain over one timestep.
     */
    [[nodiscard]] static godot::Dictionary step_rope_chain_xpbd(
        const godot::PackedVector3Array &p_positions,
        const godot::PackedVector3Array &p_velocities,
        const godot::PackedFloat32Array &p_rest_lengths,
        float p_dt,
        const godot::Vector3 &p_gravity = godot::Vector3(0.0f, -9.81f, 0.0f),
        float p_compliance = 0.0f,
        float p_damping = 0.02f,
        int64_t p_solver_iterations = 4,
        bool p_pin_start = true,
        bool p_pin_end = false
    );

    /**
     * @brief Evaluates spatial AABB boundary constraints (`CLAMP`, `WRAP`, `BOUNCE`) in batch.
     */
    [[nodiscard]] static godot::Dictionary evaluate_boundary_constraints(
        const godot::PackedVector3Array &p_positions,
        const godot::PackedVector3Array &p_velocities,
        const godot::Vector3 &p_bounds_min,
        const godot::Vector3 &p_bounds_max,
        int64_t p_mode = BOUNDARY_CLAMP,
        float p_bounce_dampening = 0.8f
    );

    /**
     * @brief Computes quadratic-falloff radial blast impulse with vertical lift bias.
     */
    [[nodiscard]] static godot::Vector3 compute_radial_blast_impulse(
        const godot::Vector3 &p_body_pos,
        const godot::Vector3 &p_blast_origin,
        float p_blast_radius,
        float p_peak_impulse,
        float p_upward_bias = 0.25f
    );

    /**
     * @brief Evaluates rigid-body translational + rotational kinetic energy (Joules).
     */
    [[nodiscard]] static float compute_kinetic_energy(
        const godot::Vector3 &p_linear_velocity,
        const godot::Vector3 &p_angular_velocity,
        float p_mass = 1.0f,
        float p_inertia = 0.4f
    );

    /**
     * @brief Computes a deterministic broadphase spatial cell / island partition hash.
     */
    [[nodiscard]] static int64_t hash_spatial_island_cell(
        const godot::Vector3 &p_position,
        float p_cell_size = 16.0f
    );

    /**
     * @brief Runs `SDFColliderRebakeBudgetQueryLogic` to gate `NEEDS_PHYSICS_REBAKE` entities
     *        within a per-frame VR budget, returning `{admitted_indices, updated_group_masks}`.
     */
    [[nodiscard]] static godot::Dictionary evaluate_sdf_rebake_budget(
        const godot::PackedVector3Array &p_positions,
        const godot::PackedInt32Array &p_group_masks,
        const godot::Vector3 &p_viewer_pos,
        int p_max_rebakes_per_frame = 2,
        bool p_clear_flag_on_admit = true
    );
};

} // namespace ideam::godot_ext
