#include "godot/narratives/narratives_task_registration.h"

#include "core/narratives/metadata_logic/causal_dependency_depth_metadata_logic.h"
#include "core/narratives/metadata_logic/story_arc_island_cluster_metadata_logic.h"
#include "core/narratives/narratives_common.h"
#include "core/narratives/query_logic/location_occupancy_query_logic.h"
#include "core/narratives/query_logic/narreme_condition_bitmask_query_logic.h"
#include "core/narratives/query_logic/relationship_graph_traversal_query_logic.h"
#include "core/narratives/transform_logic/causal_condition_wave_propagate_transform_logic.h"
#include "core/narratives/transform_logic/character_goal_plot_sync_transform_logic.h"
#include "core/narratives/transform_logic/gameplay_condition_bridge_transform_logic.h"
#include "core/narratives/transform_logic/incident_status_resolve_transform_logic.h"
#include "core/narratives/transform_logic/narrative_condition_evaluate_transform_logic.h"
#include "core/narratives/transform_logic/narrative_resource_commit_transform_logic.h"
#include "core/narratives/transform_logic/narreme_location_transfer_transform_logic.h"
#include "core/narratives/transform_logic/narreme_symbolic_similarity_transform_logic.h"
#include "core/narratives/transform_logic/plot_status_evaluate_transform_logic.h"
#include "core/narratives/transform_logic/role_best_fit_assignment_transform_logic.h"
#include "core/narratives/transform_logic/symbolic_reference_resolve_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_narratives_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<LocationOccupancyQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(NarrativesQueryLogicID::LocationOccupancy)
    );
    detail::populate_logic_ui_entry<NarremeConditionBitmaskQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(NarrativesQueryLogicID::NarremeConditionBitmask)
    );
    detail::populate_logic_ui_entry<RelationshipGraphTraversalQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(NarrativesQueryLogicID::RelationshipGraphTraversal)
    );
}

void generate_narratives_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<CausalConditionWavePropagateTransformLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesTransformLogicID::CausalConditionWavePropagate)
    );
    detail::populate_logic_ui_entry<CharacterGoalPlotSyncTransformLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesTransformLogicID::CharacterGoalPlotSync)
    );
    detail::populate_logic_ui_entry<GameplayConditionBridgeTransformLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesTransformLogicID::GameplayConditionBridge)
    );
    detail::populate_logic_ui_entry<IncidentStatusResolveTransformLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesTransformLogicID::IncidentStatusResolve)
    );
    detail::populate_logic_ui_entry<NarrativeConditionEvaluateTransformLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesTransformLogicID::NarrativeConditionEvaluate)
    );
    detail::populate_logic_ui_entry<NarrativeResourceCommitTransformLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesTransformLogicID::NarrativeResourceCommit)
    );
    detail::populate_logic_ui_entry<NarremeLocationTransferTransformLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesTransformLogicID::NarremeLocationTransfer)
    );
    detail::populate_logic_ui_entry<NarremeSymbolicSimilarityTransformLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesTransformLogicID::NarremeSymbolicSimilarity)
    );
    detail::populate_logic_ui_entry<PlotStatusEvaluateTransformLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesTransformLogicID::PlotStatusEvaluate)
    );
    detail::populate_logic_ui_entry<RoleBestFitAssignmentTransformLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesTransformLogicID::RoleBestFitAssignment)
    );
    detail::populate_logic_ui_entry<SymbolicReferenceResolveTransformLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesTransformLogicID::SymbolicReferenceResolve)
    );
}

void generate_narratives_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<CausalDependencyDepthMetadataLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesMetadataLogicID::CausalDependencyDepth)
    );
    detail::populate_logic_ui_entry<StoryArcIslandClusterMetadataLogic<>>(
        r_out, static_cast<uint32_t>(NarrativesMetadataLogicID::StoryArcIslandCluster)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_narratives_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<NarrativesTransformLogicID>(p_logic_id)) {
        case NarrativesTransformLogicID::CausalConditionWavePropagate:
            return detail::make_transform_task<CausalConditionWavePropagateTransformLogic<>>();
        case NarrativesTransformLogicID::CharacterGoalPlotSync:
            return detail::make_transform_task<CharacterGoalPlotSyncTransformLogic<>>();
        case NarrativesTransformLogicID::GameplayConditionBridge:
            return detail::make_transform_task<GameplayConditionBridgeTransformLogic<>>();
        case NarrativesTransformLogicID::IncidentStatusResolve:
            return detail::make_transform_task<IncidentStatusResolveTransformLogic<>>();
        case NarrativesTransformLogicID::NarrativeConditionEvaluate:
            return detail::make_transform_task<NarrativeConditionEvaluateTransformLogic<>>();
        case NarrativesTransformLogicID::NarrativeResourceCommit:
            return detail::make_transform_task<NarrativeResourceCommitTransformLogic<>>();
        case NarrativesTransformLogicID::NarremeLocationTransfer:
            return detail::make_transform_task<NarremeLocationTransferTransformLogic<>>();
        case NarrativesTransformLogicID::NarremeSymbolicSimilarity:
            return detail::make_transform_task<NarremeSymbolicSimilarityTransformLogic<>>();
        case NarrativesTransformLogicID::PlotStatusEvaluate:
            return detail::make_transform_task<PlotStatusEvaluateTransformLogic<>>();
        case NarrativesTransformLogicID::RoleBestFitAssignment:
            return detail::make_transform_task<RoleBestFitAssignmentTransformLogic<>>();
        case NarrativesTransformLogicID::SymbolicReferenceResolve:
            return detail::make_transform_task<SymbolicReferenceResolveTransformLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_narratives_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<NarrativesQueryLogicID>(p_logic_id)) {
        case NarrativesQueryLogicID::LocationOccupancy:
            return detail::make_query_task<LocationOccupancyQueryLogic<>>(p_op_id);
        case NarrativesQueryLogicID::NarremeConditionBitmask:
            return detail::make_query_task<NarremeConditionBitmaskQueryLogic<>>(p_op_id);
        case NarrativesQueryLogicID::RelationshipGraphTraversal:
            return detail::make_query_task<RelationshipGraphTraversalQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_narratives_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<NarrativesMetadataLogicID>(p_logic_id)) {
        case NarrativesMetadataLogicID::CausalDependencyDepth:
            return detail::make_metadata_task<CausalDependencyDepthMetadataLogic<>>();
        case NarrativesMetadataLogicID::StoryArcIslandCluster:
            return detail::make_metadata_task<StoryArcIslandClusterMetadataLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_narratives_task_domain() {
    detail::register_narrative_ai_task_domain(
        NARRATIVES_TASK_DOMAIN_NAME,
        "Narratives",
        NARRATIVES_TASK_MANIFEST_PATH,
        NARRATIVES_TASK_MANIFEST_VERSION,
        &generate_narratives_query_ui,
        &generate_narratives_transform_ui,
        &generate_narratives_metadata_ui,
        &create_narratives_transform_task,
        &create_narratives_query_task,
        &create_narratives_metadata_task
    );
}

void unregister_narratives_task_domain() {
    detail::unregister_narrative_ai_task_domain(NARRATIVES_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
