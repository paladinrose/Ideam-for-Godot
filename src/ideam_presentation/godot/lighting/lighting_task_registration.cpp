#include "godot/lighting/lighting_task_registration.h"

#include "core/lighting/metadata_logic/light_cluster_partition_metadata_logic.h"
#include "core/lighting/query_logic/light_importance_cull_query_logic.h"
#include "core/lighting/transform_logic/light_modulator_step_transform_logic.h"
#include "core/lighting/transform_logic/light_probe_sh_bake_transform_logic.h"
#include "core/lighting/transform_logic/light_server_batch_sync_transform_logic.h"
#include "core/lighting/transform_logic/light_std430_pack_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_lighting_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<LightImportanceCullQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(LightingQueryLogicId::LIGHT_IMPORTANCE_CULL)
    );
}

void generate_lighting_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<LightModulatorStepTransformLogic<>>(
        r_out, static_cast<uint32_t>(LightingTransformLogicId::LIGHT_MODULATOR_STEP)
    );
    detail::populate_logic_ui_entry<LightServerBatchSyncTransformLogic<>>(
        r_out, static_cast<uint32_t>(LightingTransformLogicId::LIGHT_SERVER_SYNC)
    );
    detail::populate_logic_ui_entry<LightStd430PackTransformLogic<>>(
        r_out, static_cast<uint32_t>(LightingTransformLogicId::LIGHT_STD430_PACK)
    );
    detail::populate_logic_ui_entry<LightProbeSHBakeTransformLogic<>>(
        r_out, static_cast<uint32_t>(LightingTransformLogicId::LIGHT_PROBE_SH_BAKE)
    );
}

void generate_lighting_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<LightClusterPartitionMetadataLogic<>>(
        r_out, static_cast<uint32_t>(LightingMetadataLogicId::LIGHT_CLUSTER_PARTITION)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_lighting_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<LightingTransformLogicId>(p_logic_id)) {
        case LightingTransformLogicId::LIGHT_MODULATOR_STEP:
            if (type_id == MemoryTypes::BYTE) {
                return detail::make_transform_task<LightModulatorStepTransformLogic<uint8_t>>();
            }
            return detail::make_transform_task<LightModulatorStepTransformLogic<float>>();
        case LightingTransformLogicId::LIGHT_SERVER_SYNC:
            switch (type_id) {
                case MemoryTypes::INT32:   return detail::make_transform_task<LightServerBatchSyncTransformLogic<int32_t>>();
                case MemoryTypes::VECTOR3: return detail::make_transform_task<LightServerBatchSyncTransformLogic<godot::Vector3>>();
                case MemoryTypes::COLOR:   return detail::make_transform_task<LightServerBatchSyncTransformLogic<godot::Color>>();
                case MemoryTypes::FLOAT32:
                default:                   return detail::make_transform_task<LightServerBatchSyncTransformLogic<float>>();
            }
        case LightingTransformLogicId::LIGHT_STD430_PACK:
            switch (type_id) {
                case MemoryTypes::VECTOR3: return detail::make_transform_task<LightStd430PackTransformLogic<godot::Vector3>>();
                case MemoryTypes::BYTE:    return detail::make_transform_task<LightStd430PackTransformLogic<uint8_t>>();
                case MemoryTypes::VECTOR4:
                default:                   return detail::make_transform_task<LightStd430PackTransformLogic<godot::Vector4>>();
            }
        case LightingTransformLogicId::LIGHT_PROBE_SH_BAKE:
            switch (type_id) {
                case MemoryTypes::VECTOR3: return detail::make_transform_task<LightProbeSHBakeTransformLogic<godot::Vector3>>();
                case MemoryTypes::COLOR:   return detail::make_transform_task<LightProbeSHBakeTransformLogic<godot::Color>>();
                case MemoryTypes::BYTE:    return detail::make_transform_task<LightProbeSHBakeTransformLogic<uint8_t>>();
                case MemoryTypes::VECTOR4:
                default:                   return detail::make_transform_task<LightProbeSHBakeTransformLogic<godot::Vector4>>();
            }
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_lighting_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<LightingQueryLogicId>(p_logic_id)) {
        case LightingQueryLogicId::LIGHT_IMPORTANCE_CULL:
            if (type_id == MemoryTypes::VECTOR4) {
                return detail::make_query_task<LightImportanceCullQueryLogic<godot::Vector4>>(p_op_id);
            }
            return detail::make_query_task<LightImportanceCullQueryLogic<godot::Vector3>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_lighting_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<LightingMetadataLogicId>(p_logic_id)) {
        case LightingMetadataLogicId::LIGHT_CLUSTER_PARTITION:
            if (type_id == MemoryTypes::VECTOR4) {
                return detail::make_metadata_task<LightClusterPartitionMetadataLogic<godot::Vector4>>();
            }
            return detail::make_metadata_task<LightClusterPartitionMetadataLogic<godot::Vector3>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_lighting_task_domain() {
    detail::register_spatial_task_domain(
        LIGHTING_TASK_DOMAIN_NAME,
        "Lighting",
        LIGHTING_TASK_MANIFEST_PATH,
        LIGHTING_TASK_MANIFEST_VERSION,
        &generate_lighting_query_ui,
        &generate_lighting_transform_ui,
        &generate_lighting_metadata_ui,
        &create_lighting_transform_task,
        &create_lighting_query_task,
        &create_lighting_metadata_task
    );
}

void unregister_lighting_task_domain() {
    detail::unregister_spatial_task_domain(LIGHTING_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
