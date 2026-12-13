#pragma once

/**
 * @file games_dod_common.h
 * @brief Data structures, buffer manifests, simulation tier enums, and composable TaskGraph
 *        topology anchors for the `IdeamGames` DOD runtime coordinator.
 *
 * Implements the 5 contiguous memory table schemas:
 *   1. EntityHierarchyBuffer
 *   2. GamePropertyBuffer
 *   3. PropertyModifierBuffer
 *   4. ActionSequenceBuffer
 *   5. InteractionArenaBuffer (+ ConsequenceCommandPOD ring buffer)
 */

#include "core/games/games_common.h"
#include "core/graphs/ideam_graph_dod.h"
#include "core/memory/memory_buffer_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"
#include "core/tasks/registration/ideam_task_registry.h"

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
#include "core/games/transform_logic/interaction_tug_of_war_resolve_transform_logic.h"
#include "core/games/transform_logic/piece_action_score_refresh_transform_logic.h"
#include "core/games/transform_logic/property_modifier_aggregate_transform_logic.h"
#include "core/games/transform_logic/property_modifier_tick_transform_logic.h"
#include "core/games/transform_logic/property_range_clamp_and_exhaust_transform_logic.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>

namespace ideam::core {

/**
 * @brief Defines where a `GameEntity` currently resides along the OOP <-> DOD simulation spectrum.
 */
enum EntitySimulationTier : uint8_t {
    SIM_TIER_PURE_DOD      = 0, ///< Simulated 100% in DOD buffers; no SceneTree Node required.
    SIM_TIER_DOD_RENDERED  = 1, ///< Simulated in DOD buffers and rendered via DOD/MultiMesh/GPU tasks.
    SIM_TIER_HYBRID_SYNCED = 2, ///< Simulated in DOD buffers and synced to/from OOP SceneTree Nodes / Gauges.
    SIM_TIER_FULL_OOP      = 3  ///< Simulated in OOP SceneTree Nodes with full Godot signals; DOD row acts as mirror.
};

/**
 * @brief Composable bitmask flags representing logical stages in the Games DOD simulation.
 */
enum GamesPipelineStageFlags : uint32_t {
    GAMES_STAGE_NONE                 = 0u,
    GAMES_STAGE_SNAPSHOT_PULL        = 1u << 0,
    GAMES_STAGE_INPUT_AND_POSSESSION = 1u << 1,
    GAMES_STAGE_HIERARCHY_AND_TIME   = 1u << 2,
    GAMES_STAGE_MODIFIER_TICK        = 1u << 3,
    GAMES_STAGE_MODIFIER_AGGREGATE   = 1u << 4,
    GAMES_STAGE_GAMEPLAY_RULES       = 1u << 5,
    GAMES_STAGE_PROPERTY_CLAMP       = 1u << 6,
    GAMES_STAGE_PIECE_ACTIONS        = 1u << 7,
    GAMES_STAGE_AGENT_ACTIONS        = 1u << 8,
    GAMES_STAGE_INTERACTION_RESOLVE  = 1u << 9,
    GAMES_STAGE_CONSEQUENCE_DRAIN    = 1u << 10,
    GAMES_STAGE_SNAPSHOT_PUSH        = 1u << 11,

    GAMES_STAGE_CORE_SIMULATION_MASK =
        GAMES_STAGE_HIERARCHY_AND_TIME  |
        GAMES_STAGE_MODIFIER_TICK       |
        GAMES_STAGE_MODIFIER_AGGREGATE  |
        GAMES_STAGE_GAMEPLAY_RULES      |
        GAMES_STAGE_PROPERTY_CLAMP      |
        GAMES_STAGE_PIECE_ACTIONS       |
        GAMES_STAGE_AGENT_ACTIONS       |
        GAMES_STAGE_INTERACTION_RESOLVE |
        GAMES_STAGE_CONSEQUENCE_DRAIN,

    GAMES_STAGE_PURE_DOD_MASK =
        GAMES_STAGE_INPUT_AND_POSSESSION |
        GAMES_STAGE_CORE_SIMULATION_MASK,

    GAMES_STAGE_HYBRID_DEFAULT_MASK =
        GAMES_STAGE_SNAPSHOT_PULL        |
        GAMES_STAGE_INPUT_AND_POSSESSION |
        GAMES_STAGE_CORE_SIMULATION_MASK |
        GAMES_STAGE_SNAPSHOT_PUSH,

    GAMES_STAGE_ALL_MASK = 0x0FFFu
};

/**
 * @brief Optional overrides when instantiating any Games task node in a `TaskGraphDOD`.
 */
struct GamesNodeExecutionConfig {
    MemoryView view                    = MemoryView::SingleElementView;
    MemoryStrategy strategy            = MemoryStrategy::FlatStrategy;
    MemoryTypes element_type           = MemoryTypes::INT32;
    int32_t execution_priority         = 0;
    bool use_registry_factory          = false;
    std::span<const GrantPartPOD> custom_requirements{};
};

/**
 * @brief Topological handle returned for each injected stage in a `TaskGraphDOD`.
 */
struct GamesStageAnchor {
    GamesPipelineStageFlags stage = GAMES_STAGE_NONE;
    NodeID entry_node             = INVALID_ID;
    NodeID exit_node              = INVALID_ID;
    std::vector<NodeID> nodes;

    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return entry_node != INVALID_ID && exit_node != INVALID_ID;
    }
};

/**
 * @brief Describes the set of `GamesStageAnchor`s injected into a `TaskGraphDOD`.
 */
struct GamesPipelineTopology {
    NodeID first_node = INVALID_ID;
    NodeID last_node  = INVALID_ID;
    std::vector<GamesStageAnchor> stages;

    [[nodiscard]] const GamesStageAnchor *get_stage_anchor(GamesPipelineStageFlags p_stage) const noexcept {
        for (const auto &anchor : stages) {
            if (anchor.stage == p_stage) {
                return &anchor;
            }
        }
        return nullptr;
    }

    [[nodiscard]] bool has_stage(GamesPipelineStageFlags p_stage) const noexcept {
        const GamesStageAnchor *anchor = get_stage_anchor(p_stage);
        return anchor != nullptr && anchor->is_valid();
    }
};

/**
 * @brief Configurable row capacities for the 5 DOD buffer tables and auxiliary arenas.
 */
struct GamesBufferCapacities {
    uint32_t max_entities                 = 4096;
    uint32_t max_properties               = 16384;
    uint32_t max_modifiers                = 32768;
    uint32_t max_actions                  = 8192;
    uint32_t max_sequence_steps           = 16384;
    uint32_t max_piece_bindings           = 16384;
    uint32_t max_interactions             = 2048;
    uint32_t max_interaction_participants = 8192;
    uint32_t max_compiled_rules           = 1024;
    uint32_t max_consequence_commands     = 4096;
    uint32_t max_players                  = 64;
};

/**
 * @brief Central directory of all `MemoryManagerDOD` buffer IDs backing the 5 logical buffer tables.
 */
struct GamesBufferManifest {
    // --- Table 1: EntityHierarchyBuffer Columns ---
    uint32_t entity_parent_id_buffer_id             = INVALID_ID;
    uint32_t entity_board_id_buffer_id              = INVALID_ID;
    uint32_t entity_archetype_mask_buffer_id        = INVALID_ID;
    uint32_t entity_group_mask_buffer_id            = INVALID_ID;
    uint32_t entity_active_flags_buffer_id          = INVALID_ID;
    uint32_t entity_local_time_scale_buffer_id      = INVALID_ID;
    uint32_t entity_effective_time_scale_buffer_id  = INVALID_ID;
    uint32_t entity_controlling_player_id_buffer_id = INVALID_ID;
    uint32_t entity_exclusivity_buffer_id           = INVALID_ID;
    uint32_t entity_object_id_buffer_id             = INVALID_ID;
    uint32_t entity_consequence_mask_buffer_id      = INVALID_ID;
    uint32_t entity_sim_tier_buffer_id              = INVALID_ID;

    // --- Table 2: GamePropertyBuffer Columns ---
    uint32_t prop_owner_entity_id_buffer_id         = INVALID_ID;
    uint32_t prop_name_id_buffer_id                 = INVALID_ID;
    uint32_t prop_base_value_buffer_id              = INVALID_ID;
    uint32_t prop_modded_value_buffer_id            = INVALID_ID;
    uint32_t prop_base_min_buffer_id                = INVALID_ID;
    uint32_t prop_modded_min_buffer_id              = INVALID_ID;
    uint32_t prop_base_max_buffer_id                = INVALID_ID;
    uint32_t prop_modded_max_buffer_id              = INVALID_ID;
    uint32_t prop_flags_buffer_id                   = INVALID_ID;
    uint32_t prop_object_id_buffer_id               = INVALID_ID;
    uint32_t prop_gauge_object_id_buffer_id         = INVALID_ID;
    uint32_t prop_telemetry_snapshot_buffer_id      = INVALID_ID;
    uint32_t prop_exhaustion_event_buffer_id        = INVALID_ID;

    // --- Table 3: PropertyModifierBuffer Columns & AoS POD Table ---
    uint32_t modifier_pod_buffer_id                 = INVALID_ID;
    uint32_t mod_target_property_idx_buffer_id      = INVALID_ID;
    uint32_t mod_value_buffer_id                    = INVALID_ID;
    uint32_t mod_starting_value_buffer_id           = INVALID_ID;
    uint32_t mod_time_limit_buffer_id               = INVALID_ID;
    uint32_t mod_current_time_buffer_id             = INVALID_ID;
    uint32_t mod_type_buffer_id                     = INVALID_ID;
    uint32_t mod_channel_buffer_id                  = INVALID_ID;
    uint32_t mod_flags_buffer_id                    = INVALID_ID;

    // --- Table 4: ActionSequenceBuffer Columns & Sub-Tables ---
    uint32_t action_owner_agent_id_buffer_id        = INVALID_ID;
    uint32_t action_base_score_buffer_id            = INVALID_ID;
    uint32_t action_current_score_buffer_id         = INVALID_ID;
    uint32_t action_priority_buffer_id              = INVALID_ID;
    uint32_t action_status_buffer_id                = INVALID_ID;
    uint32_t action_group_mask_buffer_id            = INVALID_ID;
    uint32_t action_competition_mask_buffer_id      = INVALID_ID;
    uint32_t action_refresh_time_buffer_id          = INVALID_ID;
    uint32_t action_current_time_buffer_id          = INVALID_ID;
    uint32_t action_current_step_idx_buffer_id      = INVALID_ID;
    uint32_t action_step_offset_buffer_id           = INVALID_ID;
    uint32_t action_step_count_buffer_id            = INVALID_ID;
    uint32_t action_sequence_step_pod_buffer_id     = INVALID_ID;
    uint32_t action_binding_offset_buffer_id        = INVALID_ID;
    uint32_t action_binding_count_buffer_id         = INVALID_ID;
    uint32_t action_binding_pod_buffer_id           = INVALID_ID;

    // --- Table 5: InteractionArenaBuffer & Consequence Ring ---
    uint32_t interaction_instigator_action_idx_buffer_id = INVALID_ID;
    uint32_t interaction_instigator_score_buffer_id      = INVALID_ID;
    uint32_t interaction_competition_score_buffer_id     = INVALID_ID;
    uint32_t interaction_score_diff_buffer_id            = INVALID_ID;
    uint32_t interaction_instigator_weight_buffer_id     = INVALID_ID;
    uint32_t interaction_competition_weight_buffer_id    = INVALID_ID;
    uint32_t interaction_participant_offset_buffer_id    = INVALID_ID;
    uint32_t interaction_participant_count_buffer_id     = INVALID_ID;
    uint32_t interaction_participant_pod_buffer_id       = INVALID_ID;
    uint32_t consequence_ring_buffer_id                  = INVALID_ID;
    uint32_t consequence_ring_cursor_buffer_id           = INVALID_ID;
    uint32_t consequence_drained_count_buffer_id         = INVALID_ID;

    // --- Auxiliary Gameplay Rule, Possession & Input Tables ---
    uint32_t compiled_rule_pod_buffer_id            = INVALID_ID;
    uint32_t rule_cascade_layer_buffer_id           = INVALID_ID;
    uint32_t rule_priority_buffer_id                = INVALID_ID;
    uint32_t rule_specificity_buffer_id             = INVALID_ID;
    uint32_t rule_important_flags_buffer_id         = INVALID_ID;
    uint32_t rule_output_key_buffer_id              = INVALID_ID;

    uint32_t agent_transform_pos_buffer_id          = INVALID_ID;
    uint32_t player_transform_pos_buffer_id         = INVALID_ID;
    uint32_t agent_height_vec3_buffer_id            = INVALID_ID;
    uint32_t player_height_vec3_buffer_id           = INVALID_ID;
    uint32_t agent_to_player_idx_buffer_id          = INVALID_ID;
    uint32_t possession_match_mode_buffer_id        = INVALID_ID;
    uint32_t possession_elapsed_buffer_id           = INVALID_ID;
    uint32_t possession_duration_buffer_id          = INVALID_ID;
    uint32_t possession_completion_flags_buffer_id  = INVALID_ID;

    uint32_t raw_input_vec2_buffer_id               = INVALID_ID;
    uint32_t filtered_input_vec2_buffer_id          = INVALID_ID;
    uint32_t world_move_dir_vec3_buffer_id          = INVALID_ID;
    uint32_t camera_transform_pod_buffer_id         = INVALID_ID;
    uint32_t agent_transform_pod_buffer_id          = INVALID_ID;

    // --- Ray / Gaze Hover Dwell Time Columns ---
    uint32_t entity_hover_ray_count_buffer_id       = INVALID_ID;
    uint32_t entity_hover_dwell_time_buffer_id      = INVALID_ID;

    [[nodiscard]] constexpr bool is_initialized() const noexcept {
        return entity_effective_time_scale_buffer_id != INVALID_ID &&
               prop_modded_value_buffer_id != INVALID_ID &&
               modifier_pod_buffer_id != INVALID_ID &&
               action_current_score_buffer_id != INVALID_ID &&
               interaction_score_diff_buffer_id != INVALID_ID;
    }
};

/**
 * @brief Descriptor for reading/writing a row across `EntityHierarchyBuffer` columns.
 */
struct EntityHierarchyRowPOD {
    uint32_t parent_entity_id     = INVALID_ID;
    int32_t board_id              = -1;
    uint32_t archetype_mask       = ENTITY_ARCHETYPE_PIECE;
    uint64_t group_mask           = 0ULL;
    uint32_t active_flags         = ENTITY_FLAG_ENABLED | ENTITY_FLAG_INITIALIZED | ENTITY_FLAG_PROCESSED;
    float local_time_scale        = 1.0f;
    float effective_time_scale    = 1.0f;
    int32_t controlling_player_id = -1;
    uint8_t exclusivity           = AGENT_EXCLUSIVITY_NONE;
    uint8_t simulation_tier       = SIM_TIER_PURE_DOD;
    uint64_t object_id            = 0ULL;
};

/**
 * @brief Descriptor for reading/writing a row across `GamePropertyBuffer` columns.
 */
struct GamePropertyRowPOD {
    uint32_t owner_entity_id = INVALID_ID;
    uint32_t property_name_id = 0u;
    int32_t base_value       = 100;
    int32_t modded_value     = 100;
    int32_t base_min         = 0;
    int32_t modded_min       = 0;
    int32_t base_max         = 100;
    int32_t modded_max       = 100;
    uint16_t property_flags  = PROP_FLAG_DEFAULT_MASK;
    uint64_t object_id       = 0ULL;
    uint64_t gauge_object_id = 0ULL;
};

/**
 * @brief Descriptor for reading/writing a row across `ActionSequenceBuffer` columns.
 */
struct ActionSequenceRowPOD {
    uint32_t owner_agent_id    = INVALID_ID;
    int32_t base_score         = 0;
    int32_t current_score      = 0;
    int32_t priority           = 0;
    int32_t status             = ACTION_STATUS_AVAILABLE;
    uint64_t action_group_mask = 0ULL;
    uint64_t competition_mask  = 0ULL;
    float refresh_time         = 0.0f;
    float current_time         = 0.0f;
    int32_t current_step_idx   = 0;
    uint32_t step_offset       = 0u;
    uint32_t step_count        = 0u;
    uint32_t binding_offset    = 0u;
    uint32_t binding_count     = 0u;
};

/**
 * @brief Descriptor for reading/writing a row across `InteractionArenaBuffer` columns.
 */
struct InteractionArenaRowPOD {
    uint32_t instigator_action_idx = INVALID_ID;
    int32_t instigator_score       = 0;
    int32_t competition_score      = 0;
    int32_t score_diff             = 0;
    float instigator_weight        = 1.0f;
    float competition_weight       = 1.0f;
    uint32_t participant_offset    = 0u;
    uint32_t participant_count     = 0u;
};

} // namespace ideam::core
