#include "godot/games/games_task_registration.h"

#include "core/games/games_common.h"
#include "core/games/metadata_logic/board_presence_partition_metadata_logic.h"
#include "core/games/metadata_logic/gameplay_rule_specificity_metadata_logic.h"
#include "core/games/query_logic/action_competition_conflict_query_logic.h"
#include "core/games/query_logic/agent_exclusivity_filter_query_logic.h"
#include "core/games/query_logic/gameplay_rule_selector_query_logic.h"
#include "core/games/query_logic/property_exhausted_or_locked_query_logic.h"
#include "core/games/transform_logic/agent_action_sequence_step_transform_logic.h"
#include "core/games/transform_logic/agent_possession_transform_blend_transform_logic.h"
#include "core/games/transform_logic/consequence_ring_drain_transform_logic.h"
#include "core/games/transform_logic/control_map_input_filter_transform_logic.h"
#include "core/games/transform_logic/entity_time_scale_cascade_transform_logic.h"
#include "core/games/transform_logic/game_entity_snapshot_sync_transform_logic.h"
#include "core/games/transform_logic/gameplay_rule_apply_transform_logic.h"
#include "core/games/transform_logic/gauge_batch_telemetry_transform_logic.h"
#include "core/games/transform_logic/interaction_tug_of_war_resolve_transform_logic.h"
#include "core/games/transform_logic/piece_action_score_refresh_transform_logic.h"
#include "core/games/transform_logic/property_modifier_aggregate_transform_logic.h"
#include "core/games/transform_logic/property_modifier_tick_transform_logic.h"
#include "core/games/transform_logic/property_range_clamp_and_exhaust_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_games_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ActionCompetitionConflictQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(GamesQueryLogicId::ACTION_COMPETITION_CONFLICT)
    );
    detail::populate_logic_ui_entry<AgentExclusivityFilterQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(GamesQueryLogicId::AGENT_EXCLUSIVITY_FILTER)
    );
    detail::populate_logic_ui_entry<GameplayRuleSelectorQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(GamesQueryLogicId::GAMEPLAY_RULE_SELECTOR)
    );
    detail::populate_logic_ui_entry<PropertyExhaustedOrLockedQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(GamesQueryLogicId::PROPERTY_EXHAUSTED_OR_LOCKED)
    );
}

void generate_games_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<AgentActionSequenceStepTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::AGENT_ACTION_SEQUENCE_STEP)
    );
    detail::populate_logic_ui_entry<AgentPossessionTransformBlendTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::AGENT_POSSESSION_TRANSFORM_BLEND)
    );
    detail::populate_logic_ui_entry<ConsequenceRingDrainTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::CONSEQUENCE_RING_DRAIN)
    );
    detail::populate_logic_ui_entry<ControlMapInputFilterTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::CONTROL_MAP_INPUT_FILTER)
    );
    detail::populate_logic_ui_entry<EntityTimeScaleCascadeTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::ENTITY_TIME_SCALE_CASCADE)
    );
    detail::populate_logic_ui_entry<GameEntitySnapshotSyncTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::GAME_ENTITY_SNAPSHOT_SYNC)
    );
    detail::populate_logic_ui_entry<GameplayRuleApplyTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::GAMEPLAY_RULE_APPLY)
    );
    detail::populate_logic_ui_entry<InteractionTugOfWarResolveTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::INTERACTION_TUG_OF_WAR_RESOLVE)
    );
    detail::populate_logic_ui_entry<PieceActionScoreRefreshTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::PIECE_ACTION_SCORE_REFRESH)
    );
    detail::populate_logic_ui_entry<PropertyModifierAggregateTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::PROPERTY_MODIFIER_AGGREGATE)
    );
    detail::populate_logic_ui_entry<PropertyModifierTickTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::PROPERTY_MODIFIER_TICK)
    );
    detail::populate_logic_ui_entry<PropertyRangeClampAndExhaustTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::PROPERTY_RANGE_CLAMP_AND_EXHAUST)
    );
    detail::populate_logic_ui_entry<GaugeBatchTelemetryTransformLogic<>>(
        r_out, static_cast<uint32_t>(GamesTransformLogicId::GAUGE_BATCH_TELEMETRY)
    );
}

void generate_games_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<BoardPresencePartitionMetadataLogic<>>(
        r_out, static_cast<uint32_t>(GamesMetadataLogicId::BOARD_PRESENCE_PARTITION)
    );
    detail::populate_logic_ui_entry<GameplayRuleSpecificityMetadataLogic<>>(
        r_out, static_cast<uint32_t>(GamesMetadataLogicId::GAMEPLAY_RULE_SPECIFICITY)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_games_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;

    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<GamesTransformLogicId>(p_logic_id)) {
        case GamesTransformLogicId::AGENT_ACTION_SEQUENCE_STEP:
            return detail::make_transform_task<AgentActionSequenceStepTransformLogic<int32_t>>();
        case GamesTransformLogicId::AGENT_POSSESSION_TRANSFORM_BLEND:
            if (type_id == MemoryTypes::VECTOR4) {
                return detail::make_transform_task<AgentPossessionTransformBlendTransformLogic<godot::Vector4>>();
            }
            return detail::make_transform_task<AgentPossessionTransformBlendTransformLogic<godot::Vector3>>();
        case GamesTransformLogicId::CONSEQUENCE_RING_DRAIN:
            return detail::make_transform_task<ConsequenceRingDrainTransformLogic<void *>>();
        case GamesTransformLogicId::CONTROL_MAP_INPUT_FILTER:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<ControlMapInputFilterTransformLogic<float>>();
            }
            return detail::make_transform_task<ControlMapInputFilterTransformLogic<godot::Vector2>>();
        case GamesTransformLogicId::ENTITY_TIME_SCALE_CASCADE:
            return detail::make_transform_task<EntityTimeScaleCascadeTransformLogic<float>>();
        case GamesTransformLogicId::GAME_ENTITY_SNAPSHOT_SYNC:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<GameEntitySnapshotSyncTransformLogic<float>>();
            }
            return detail::make_transform_task<GameEntitySnapshotSyncTransformLogic<int32_t>>();
        case GamesTransformLogicId::GAMEPLAY_RULE_APPLY:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<GameplayRuleApplyTransformLogic<float>>();
            }
            return detail::make_transform_task<GameplayRuleApplyTransformLogic<int32_t>>();
        case GamesTransformLogicId::INTERACTION_TUG_OF_WAR_RESOLVE:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<InteractionTugOfWarResolveTransformLogic<float>>();
            }
            return detail::make_transform_task<InteractionTugOfWarResolveTransformLogic<int32_t>>();
        case GamesTransformLogicId::PIECE_ACTION_SCORE_REFRESH:
            return detail::make_transform_task<PieceActionScoreRefreshTransformLogic<int32_t>>();
        case GamesTransformLogicId::PROPERTY_MODIFIER_AGGREGATE:
            return detail::make_transform_task<PropertyModifierAggregateTransformLogic<int32_t>>();
        case GamesTransformLogicId::PROPERTY_MODIFIER_TICK:
            return detail::make_transform_task<PropertyModifierTickTransformLogic<float>>();
        case GamesTransformLogicId::PROPERTY_RANGE_CLAMP_AND_EXHAUST:
            return detail::make_transform_task<PropertyRangeClampAndExhaustTransformLogic<int32_t>>();
        case GamesTransformLogicId::GAUGE_BATCH_TELEMETRY:
            if (type_id == MemoryTypes::INT32) {
                return detail::make_transform_task<GaugeBatchTelemetryTransformLogic<int32_t>>();
            }
            return detail::make_transform_task<GaugeBatchTelemetryTransformLogic<float>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_games_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;

    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<GamesQueryLogicId>(p_logic_id)) {
        case GamesQueryLogicId::ACTION_COMPETITION_CONFLICT:
            if (type_id == MemoryTypes::INT32) {
                return detail::make_query_task<ActionCompetitionConflictQueryLogic<int32_t>>(p_op_id);
            }
            return detail::make_query_task<ActionCompetitionConflictQueryLogic<int64_t>>(p_op_id);
        case GamesQueryLogicId::AGENT_EXCLUSIVITY_FILTER:
            return detail::make_query_task<AgentExclusivityFilterQueryLogic<int32_t>>(p_op_id);
        case GamesQueryLogicId::GAMEPLAY_RULE_SELECTOR:
            return detail::make_query_task<GameplayRuleSelectorQueryLogic<int32_t>>(p_op_id);
        case GamesQueryLogicId::PROPERTY_EXHAUSTED_OR_LOCKED:
            return detail::make_query_task<PropertyExhaustedOrLockedQueryLogic<int32_t>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_games_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<GamesMetadataLogicId>(p_logic_id)) {
        case GamesMetadataLogicId::BOARD_PRESENCE_PARTITION:
            return detail::make_metadata_task<BoardPresencePartitionMetadataLogic<int32_t>>();
        case GamesMetadataLogicId::GAMEPLAY_RULE_SPECIFICITY:
            return detail::make_metadata_task<GameplayRuleSpecificityMetadataLogic<int32_t>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_games_task_domain() {
    detail::register_spatial_task_domain(
        GAMES_TASK_DOMAIN_NAME,
        "Games",
        GAMES_TASK_MANIFEST_PATH,
        GAMES_TASK_MANIFEST_VERSION,
        &generate_games_query_ui,
        &generate_games_transform_ui,
        &generate_games_metadata_ui,
        &create_games_transform_task,
        &create_games_query_task,
        &create_games_metadata_task
    );
}

void unregister_games_task_domain() {
    detail::unregister_spatial_task_domain(GAMES_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
