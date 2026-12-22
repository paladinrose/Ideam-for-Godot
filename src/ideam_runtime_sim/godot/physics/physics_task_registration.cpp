#include "godot/physics/physics_task_registration.h"

#include "core/physics/metadata_logic/physics_collision_layer_and_island_metadata_logic.h"
#include "core/physics/query_logic/physics_broadphase_overlap_query_logic.h"
#include "core/physics/query_logic/physics_kinetic_energy_and_sleep_query_logic.h"
#include "core/physics/query_logic/sdf_collider_rebake_budget_query_logic.h"
#include "core/physics/transform_logic/boundary_constraint_transform_logic.h"
#include "core/physics/transform_logic/collision_shape_mesh_sync_transform_logic.h"
#include "core/physics/transform_logic/euler_integration_transform_logic.h"
#include "core/physics/transform_logic/jolt_convex_and_heightmap_shape_sync_transform_logic.h"
#include "core/physics/transform_logic/jolt_joint_motor_and_limit_sync_transform_logic.h"
#include "core/physics/transform_logic/physics_batch_raycast_and_shape_cast_transform_logic.h"
#include "core/physics/transform_logic/physics_body_state_batch_sync_transform_logic.h"
#include "core/physics/transform_logic/physics_impulse_and_force_batch_transform_logic.h"
#include "core/physics/transform_logic/xpbd_vertex_soft_body_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_physics_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<PhysicsBroadphaseOverlapQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(PhysicsQueryLogicId::PHYSICS_BROADPHASE_OVERLAP)
    );
    detail::populate_logic_ui_entry<PhysicsKineticEnergyAndSleepQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(PhysicsQueryLogicId::PHYSICS_KINETIC_ENERGY_AND_SLEEP)
    );
    detail::populate_logic_ui_entry<SDFColliderRebakeBudgetQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(PhysicsQueryLogicId::SDF_COLLIDER_REBAKE_BUDGET)
    );
}

void generate_physics_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<BoundaryConstraintTransformLogic<>>(
        r_out, static_cast<uint32_t>(PhysicsTransformLogicId::BOUNDARY_CONSTRAINT)
    );
    detail::populate_logic_ui_entry<CollisionShapeMeshSyncTransformLogic<>>(
        r_out, static_cast<uint32_t>(PhysicsTransformLogicId::COLLISION_SHAPE_MESH_SYNC)
    );
    detail::populate_logic_ui_entry<EulerIntegrationTransformLogic<>>(
        r_out, static_cast<uint32_t>(PhysicsTransformLogicId::EULER_INTEGRATION)
    );
    detail::populate_logic_ui_entry<JoltConvexAndHeightmapShapeSyncTransformLogic<>>(
        r_out, static_cast<uint32_t>(PhysicsTransformLogicId::JOLT_CONVEX_AND_HEIGHTMAP_SHAPE_SYNC)
    );
    detail::populate_logic_ui_entry<JoltJointMotorAndLimitSyncTransformLogic<>>(
        r_out, static_cast<uint32_t>(PhysicsTransformLogicId::JOLT_JOINT_MOTOR_AND_LIMIT_SYNC)
    );
    detail::populate_logic_ui_entry<PhysicsBatchRaycastAndShapeCastTransformLogic<>>(
        r_out, static_cast<uint32_t>(PhysicsTransformLogicId::PHYSICS_BATCH_RAYCAST_AND_SHAPE_CAST)
    );
    detail::populate_logic_ui_entry<PhysicsBodyStateBatchSyncTransformLogic<>>(
        r_out, static_cast<uint32_t>(PhysicsTransformLogicId::PHYSICS_BODY_STATE_BATCH_SYNC)
    );
    detail::populate_logic_ui_entry<PhysicsImpulseAndForceBatchTransformLogic<>>(
        r_out, static_cast<uint32_t>(PhysicsTransformLogicId::PHYSICS_IMPULSE_AND_FORCE_BATCH)
    );
    detail::populate_logic_ui_entry<XPBDVertexSoftBodyTransformLogic<>>(
        r_out, static_cast<uint32_t>(PhysicsTransformLogicId::XPBD_VERTEX_SOFT_BODY)
    );
}

void generate_physics_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<PhysicsCollisionLayerAndIslandMetadataLogic<>>(
        r_out, static_cast<uint32_t>(PhysicsMetadataLogicId::PHYSICS_COLLISION_LAYER_AND_ISLAND)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_physics_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;

    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<PhysicsTransformLogicId>(p_logic_id)) {
        case PhysicsTransformLogicId::BOUNDARY_CONSTRAINT:
            return detail::make_transform_task<BoundaryConstraintTransformLogic<godot::Vector3>>();
        case PhysicsTransformLogicId::COLLISION_SHAPE_MESH_SYNC:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<CollisionShapeMeshSyncTransformLogic<float>>();
            }
            return detail::make_transform_task<CollisionShapeMeshSyncTransformLogic<godot::Vector3>>();
        case PhysicsTransformLogicId::EULER_INTEGRATION:
            switch (type_id) {
                case MemoryTypes::FLOAT32:
                    return detail::make_transform_task<EulerIntegrationTransformLogic<float>>();
                case MemoryTypes::FLOAT64:
                    return detail::make_transform_task<EulerIntegrationTransformLogic<double>>();
                case MemoryTypes::VECTOR2:
                    return detail::make_transform_task<EulerIntegrationTransformLogic<godot::Vector2>>();
                case MemoryTypes::VECTOR4:
                    return detail::make_transform_task<EulerIntegrationTransformLogic<godot::Vector4>>();
                default:
                    return detail::make_transform_task<EulerIntegrationTransformLogic<godot::Vector3>>();
            }
        case PhysicsTransformLogicId::JOLT_CONVEX_AND_HEIGHTMAP_SHAPE_SYNC:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<JoltConvexAndHeightmapShapeSyncTransformLogic<float>>();
            }
            return detail::make_transform_task<JoltConvexAndHeightmapShapeSyncTransformLogic<godot::Vector3>>();
        case PhysicsTransformLogicId::JOLT_JOINT_MOTOR_AND_LIMIT_SYNC:
            return detail::make_transform_task<JoltJointMotorAndLimitSyncTransformLogic<>>();
        case PhysicsTransformLogicId::PHYSICS_BATCH_RAYCAST_AND_SHAPE_CAST:
            return detail::make_transform_task<PhysicsBatchRaycastAndShapeCastTransformLogic<>>();
        case PhysicsTransformLogicId::PHYSICS_BODY_STATE_BATCH_SYNC:
            return detail::make_transform_task<PhysicsBodyStateBatchSyncTransformLogic<>>();
        case PhysicsTransformLogicId::PHYSICS_IMPULSE_AND_FORCE_BATCH:
            return detail::make_transform_task<PhysicsImpulseAndForceBatchTransformLogic<>>();
        case PhysicsTransformLogicId::XPBD_VERTEX_SOFT_BODY:
            return detail::make_transform_task<XPBDVertexSoftBodyTransformLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_physics_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<PhysicsQueryLogicId>(p_logic_id)) {
        case PhysicsQueryLogicId::PHYSICS_BROADPHASE_OVERLAP:
            return detail::make_query_task<PhysicsBroadphaseOverlapQueryLogic<>>(p_op_id);
        case PhysicsQueryLogicId::PHYSICS_KINETIC_ENERGY_AND_SLEEP:
            return detail::make_query_task<PhysicsKineticEnergyAndSleepQueryLogic<>>(p_op_id);
        case PhysicsQueryLogicId::SDF_COLLIDER_REBAKE_BUDGET:
            return detail::make_query_task<SDFColliderRebakeBudgetQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_physics_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<PhysicsMetadataLogicId>(p_logic_id)) {
        case PhysicsMetadataLogicId::PHYSICS_COLLISION_LAYER_AND_ISLAND:
            return detail::make_metadata_task<PhysicsCollisionLayerAndIslandMetadataLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_physics_task_domain() {
    detail::register_spatial_task_domain(
        PHYSICS_TASK_DOMAIN_NAME,
        "Physics",
        PHYSICS_TASK_MANIFEST_PATH,
        PHYSICS_TASK_MANIFEST_VERSION,
        &generate_physics_query_ui,
        &generate_physics_transform_ui,
        &generate_physics_metadata_ui,
        &create_physics_transform_task,
        &create_physics_query_task,
        &create_physics_metadata_task
    );
}

void unregister_physics_task_domain() {
    detail::unregister_spatial_task_domain(PHYSICS_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
