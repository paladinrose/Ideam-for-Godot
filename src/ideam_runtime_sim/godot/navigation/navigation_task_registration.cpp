#include "godot/navigation/navigation_task_registration.h"

#include "core/navigation/metadata_logic/nav_spatial_cell_and_layer_metadata_logic.h"
#include "core/navigation/query_logic/influence_threshold_query_logic.h"
#include "core/navigation/query_logic/nav_arrival_and_proximity_query_logic.h"
#include "core/navigation/transform_logic/crowd_steering_transform_logic.h"
#include "core/navigation/transform_logic/flow_field_sample_transform_logic.h"
#include "core/navigation/transform_logic/flow_field_solve_transform_logic.h"
#include "core/navigation/transform_logic/influence_map_diffuse_decay_transform_logic.h"
#include "core/navigation/transform_logic/nav_server_path_batch_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_navigation_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<NavArrivalAndProximityQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(NavigationQueryLogicId::NAV_ARRIVAL_AND_PROXIMITY)
    );
    detail::populate_logic_ui_entry<InfluenceThresholdQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(NavigationQueryLogicId::INFLUENCE_THRESHOLD)
    );
}

void generate_navigation_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<NavServerPathBatchTransformLogic<>>(
        r_out, static_cast<uint32_t>(NavigationTransformLogicId::NAV_SERVER_PATH_BATCH)
    );
    detail::populate_logic_ui_entry<FlowFieldSolveTransformLogic<>>(
        r_out, static_cast<uint32_t>(NavigationTransformLogicId::FLOW_FIELD_SOLVE)
    );
    detail::populate_logic_ui_entry<FlowFieldSampleTransformLogic<>>(
        r_out, static_cast<uint32_t>(NavigationTransformLogicId::FLOW_FIELD_SAMPLE)
    );
    detail::populate_logic_ui_entry<CrowdSteeringTransformLogic<>>(
        r_out, static_cast<uint32_t>(NavigationTransformLogicId::CROWD_STEERING)
    );
    detail::populate_logic_ui_entry<InfluenceMapDiffuseDecayTransformLogic<>>(
        r_out, static_cast<uint32_t>(NavigationTransformLogicId::INFLUENCE_MAP_DIFFUSE_DECAY)
    );
}

void generate_navigation_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<NavSpatialCellAndLayerMetadataLogic<>>(
        r_out, static_cast<uint32_t>(NavigationMetadataLogicId::NAV_SPATIAL_CELL_AND_LAYER)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_navigation_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;

    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<NavigationTransformLogicId>(p_logic_id)) {
        case NavigationTransformLogicId::NAV_SERVER_PATH_BATCH:
            if (type_id == MemoryTypes::VECTOR2) {
                return detail::make_transform_task<NavServerPathBatchTransformLogic<godot::Vector2>>();
            }
            return detail::make_transform_task<NavServerPathBatchTransformLogic<godot::Vector3>>();
        case NavigationTransformLogicId::FLOW_FIELD_SOLVE:
            return detail::make_transform_task<FlowFieldSolveTransformLogic<>>();
        case NavigationTransformLogicId::FLOW_FIELD_SAMPLE:
            return detail::make_transform_task<FlowFieldSampleTransformLogic<>>();
        case NavigationTransformLogicId::CROWD_STEERING:
            return detail::make_transform_task<CrowdSteeringTransformLogic<>>();
        case NavigationTransformLogicId::INFLUENCE_MAP_DIFFUSE_DECAY:
            return detail::make_transform_task<InfluenceMapDiffuseDecayTransformLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_navigation_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;

    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<NavigationQueryLogicId>(p_logic_id)) {
        case NavigationQueryLogicId::NAV_ARRIVAL_AND_PROXIMITY:
            return detail::make_query_task<NavArrivalAndProximityQueryLogic<>>(p_op_id);
        case NavigationQueryLogicId::INFLUENCE_THRESHOLD:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_query_task<InfluenceThresholdQueryLogic<float>>(p_op_id);
            }
            return detail::make_query_task<InfluenceThresholdQueryLogic<godot::Vector3>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_navigation_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;

    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<NavigationMetadataLogicId>(p_logic_id)) {
        case NavigationMetadataLogicId::NAV_SPATIAL_CELL_AND_LAYER:
            if (type_id == MemoryTypes::VECTOR2) {
                return detail::make_metadata_task<NavSpatialCellAndLayerMetadataLogic<godot::Vector2>>();
            }
            return detail::make_metadata_task<NavSpatialCellAndLayerMetadataLogic<godot::Vector3>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_navigation_task_domain() {
    detail::register_spatial_task_domain(
        NAVIGATION_TASK_DOMAIN_NAME,
        "Navigation",
        NAVIGATION_TASK_MANIFEST_PATH,
        NAVIGATION_TASK_MANIFEST_VERSION,
        &generate_navigation_query_ui,
        &generate_navigation_transform_ui,
        &generate_navigation_metadata_ui,
        &create_navigation_transform_task,
        &create_navigation_query_task,
        &create_navigation_metadata_task
    );
}

void unregister_navigation_task_domain() {
    detail::unregister_spatial_task_domain(NAVIGATION_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
