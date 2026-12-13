#include "godot/world_streaming/world_streaming_task_registration.h"

#include "core/world_streaming/metadata_logic/streaming_cell_hash_partition_metadata_logic.h"
#include "core/world_streaming/metadata_logic/streaming_target_relevance_metadata_logic.h"
#include "core/world_streaming/query_logic/instance_frustum_cull_query_logic.h"
#include "core/world_streaming/query_logic/streaming_request_budget_query_logic.h"
#include "core/world_streaming/transform_logic/hlod_cluster_aggregate_transform_logic.h"
#include "core/world_streaming/transform_logic/instance_batch_pack_transform_logic.h"
#include "core/world_streaming/transform_logic/particle_lod_eval_transform_logic.h"
#include "core/world_streaming/transform_logic/streaming_channel_residency_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_world_streaming_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<StreamingCellHashPartitionMetadataLogic<>>(
        r_out, static_cast<uint32_t>(WorldStreamingMetadataLogicId::CELL_HASH_PARTITION)
    );
    detail::populate_logic_ui_entry<StreamingTargetRelevanceMetadataLogic<>>(
        r_out, static_cast<uint32_t>(WorldStreamingMetadataLogicId::TARGET_RELEVANCE_SCORE)
    );
}

void generate_world_streaming_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<StreamingRequestBudgetQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(WorldStreamingQueryLogicId::REQUEST_BUDGET_QUEUE)
    );
    detail::populate_logic_ui_entry<InstanceFrustumCullQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(WorldStreamingQueryLogicId::INSTANCE_FRUSTUM_CULL)
    );
}

void generate_world_streaming_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<StreamingChannelResidencyTransformLogic<>>(
        r_out, static_cast<uint32_t>(WorldStreamingTransformLogicId::CHANNEL_RESIDENCY_EVAL)
    );
    detail::populate_logic_ui_entry<HLODClusterAggregateTransformLogic<>>(
        r_out, static_cast<uint32_t>(WorldStreamingTransformLogicId::HLOD_CLUSTER_AGGREGATE)
    );
    detail::populate_logic_ui_entry<InstanceBatchPackTransformLogic<>>(
        r_out, static_cast<uint32_t>(WorldStreamingTransformLogicId::INSTANCE_BATCH_PACK)
    );
    detail::populate_logic_ui_entry<ParticleLodEvalTransformLogic<>>(
        r_out, static_cast<uint32_t>(WorldStreamingTransformLogicId::PARTICLE_LOD_EVAL)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_world_streaming_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<WorldStreamingMetadataLogicId>(p_logic_id)) {
        case WorldStreamingMetadataLogicId::CELL_HASH_PARTITION:
            return detail::make_metadata_task<StreamingCellHashPartitionMetadataLogic<>>();
        case WorldStreamingMetadataLogicId::TARGET_RELEVANCE_SCORE:
            return detail::make_metadata_task<StreamingTargetRelevanceMetadataLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_world_streaming_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<WorldStreamingQueryLogicId>(p_logic_id)) {
        case WorldStreamingQueryLogicId::REQUEST_BUDGET_QUEUE:
            return detail::make_query_task<StreamingRequestBudgetQueryLogic<>>(p_op_id);
        case WorldStreamingQueryLogicId::INSTANCE_FRUSTUM_CULL:
            return detail::make_query_task<InstanceFrustumCullQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_world_streaming_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<WorldStreamingTransformLogicId>(p_logic_id)) {
        case WorldStreamingTransformLogicId::CHANNEL_RESIDENCY_EVAL:
            return detail::make_transform_task<StreamingChannelResidencyTransformLogic<>>();
        case WorldStreamingTransformLogicId::HLOD_CLUSTER_AGGREGATE:
            return detail::make_transform_task<HLODClusterAggregateTransformLogic<>>();
        case WorldStreamingTransformLogicId::INSTANCE_BATCH_PACK:
            return detail::make_transform_task<InstanceBatchPackTransformLogic<>>();
        case WorldStreamingTransformLogicId::PARTICLE_LOD_EVAL:
            return detail::make_transform_task<ParticleLodEvalTransformLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_world_streaming_task_domain() {
    detail::register_spatial_task_domain(
        WORLD_STREAMING_TASK_DOMAIN_NAME,
        "WorldStreaming",
        WORLD_STREAMING_TASK_MANIFEST_PATH,
        WORLD_STREAMING_TASK_MANIFEST_VERSION,
        &generate_world_streaming_query_ui,
        &generate_world_streaming_transform_ui,
        &generate_world_streaming_metadata_ui,
        &create_world_streaming_transform_task,
        &create_world_streaming_query_task,
        &create_world_streaming_metadata_task
    );
}

void unregister_world_streaming_task_domain() {
    detail::unregister_spatial_task_domain(WORLD_STREAMING_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
