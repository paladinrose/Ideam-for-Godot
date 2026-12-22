#pragma once

/**
 * @file physics_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamPhysics` (`ideam_runtime_sim`).
 *
 * Registers the `"IdeamPhysics"` `TaskDomainPack` (9 Transform, 2 Query, 1 Metadata = 12 DOD
 * Jolt3D / XPBD / integration / constraint tasks) with `IdeamTaskRegistry` at scene init and
 * cleanly detaches factories prior to module unload.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *PHYSICS_TASK_DOMAIN_NAME   = "IdeamPhysics";
inline constexpr const char *PHYSICS_TASK_MANIFEST_PATH = "res://addons/ideam/resources/physics_task_manifest.tres";
inline constexpr int PHYSICS_TASK_MANIFEST_VERSION      = 1;

/**
 * @brief Stable logic IDs for `IdeamPhysics` Transform tasks.
 */
enum class PhysicsTransformLogicId : uint32_t {
    BOUNDARY_CONSTRAINT                  = 0,
    COLLISION_SHAPE_MESH_SYNC            = 1,
    EULER_INTEGRATION                    = 2,
    JOLT_CONVEX_AND_HEIGHTMAP_SHAPE_SYNC = 3,
    JOLT_JOINT_MOTOR_AND_LIMIT_SYNC      = 4,
    PHYSICS_BATCH_RAYCAST_AND_SHAPE_CAST = 5,
    PHYSICS_BODY_STATE_BATCH_SYNC        = 6,
    PHYSICS_IMPULSE_AND_FORCE_BATCH      = 7,
    XPBD_VERTEX_SOFT_BODY                = 8,
    COUNT                                = 9
};

/**
 * @brief Stable logic IDs for `IdeamPhysics` Query tasks.
 */
enum class PhysicsQueryLogicId : uint32_t {
    PHYSICS_BROADPHASE_OVERLAP        = 0,
    PHYSICS_KINETIC_ENERGY_AND_SLEEP  = 1,
    SDF_COLLIDER_REBAKE_BUDGET        = 2,
    COUNT                             = 3
};

/**
 * @brief Stable logic IDs for `IdeamPhysics` Metadata tasks.
 */
enum class PhysicsMetadataLogicId : uint32_t {
    PHYSICS_COLLISION_LAYER_AND_ISLAND = 0,
    COUNT                              = 1
};

/**
 * @brief Registers the `"IdeamPhysics"` domain pack, UI generators, and runtime task factories.
 */
void register_physics_task_domain();

/**
 * @brief Unregisters `"IdeamPhysics"` callbacks from `ideam::core::IdeamTaskRegistry`.
 */
void unregister_physics_task_domain();

} // namespace ideam::godot_ext
