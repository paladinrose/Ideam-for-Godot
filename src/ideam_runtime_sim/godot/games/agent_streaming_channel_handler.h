#pragma once

/**
 * @file agent_streaming_channel_handler.h
 * @brief `IStreamingChannelHandler` implementation for `STREAMING_CHANNEL_TYPE_AGENTS`
 *        (`"ideam.streaming.handler.agents"`), managing SoA Archetype <-> AoS Entity <->
 *        SceneTree Node Hierarchy transitions against Tier 0's D1.5a2 streaming contract.
 */

#include "export.h"
#include "core/games/games_agent_streaming_common.h"
#include "core/streaming/i_streaming_channel_handler.h"
#include "core/streaming/streaming_contract_types.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ideam::godot_ext {

class DataOrientedGame;

/**
 * @brief Streaming channel handler coordinating `AgentStreamingTier` representation transitions
 *        (`SOA_ARCHETYPE` <-> `AOS_ENTITY` <-> `NODE_HIERARCHY`) for `DataOrientedGame`.
 */
class IDEAM_RUNTIME_SIM_API AgentStreamingChannelHandler : public core::IStreamingChannelHandler {
private:
    struct ArchetypeBinding {
        godot::Ref<godot::PackedScene> scene;
        godot::NodePath parent_path;
        uint32_t default_agent_count = 4u;
    };

    struct CellResidency {
        uint64_t cell_id = 0ULL;
        core::AgentStreamingTier tier = core::AgentStreamingTier::SOA_ARCHETYPE;
        core::AgentArchetypeCellSummaryPOD summary{};
        std::vector<core::AgentStreamingEntityPOD> aos_entities;
    };

    struct ChannelState {
        core::StreamingChannelDescPOD desc{};
        std::unordered_map<uint64_t, CellResidency> cells;
    };

    godot::ObjectID dod_game_id_;
    std::unordered_map<uint32_t, ChannelState> channels_;
    std::unordered_map<uint32_t, ArchetypeBinding> archetypes_;

    [[nodiscard]] DataOrientedGame *_resolve_dod_game() const;
    [[nodiscard]] godot::Node *_resolve_spawn_parent(const ArchetypeBinding &p_binding, DataOrientedGame *p_game) const;
    void _promote_cell_to_tier(
        ChannelState &r_channel,
        CellResidency &r_cell,
        core::AgentStreamingTier p_target_tier,
        core::MemoryManagerDOD &p_memory
    );
    void _release_cell_resources(CellResidency &r_cell);
    void _write_cell_to_channel_buffer(
        const ChannelState &p_channel,
        const CellResidency &p_cell,
        core::MemoryManagerDOD &p_memory
    ) const;

public:
    AgentStreamingChannelHandler() = default;
    ~AgentStreamingChannelHandler() override;

    /** @brief Returns the process-wide `AgentStreamingChannelHandler` singleton owned by `ideam_runtime_sim`. */
    static AgentStreamingChannelHandler &get_singleton();

    /** @brief Binds (or unbinds with `nullptr`) the active `DataOrientedGame` receiving tier syncs. */
    void bind_data_oriented_game(DataOrientedGame *p_game) noexcept;
    /** @brief Returns the currently bound `DataOrientedGame`, or `nullptr` if invalid/unbound. */
    [[nodiscard]] DataOrientedGame *get_bound_data_oriented_game() const;

    /** @brief Registers a `PackedScene` template and optional spawn parent for `p_archetype_id`. */
    void register_archetype(
        uint32_t p_archetype_id,
        const godot::Ref<godot::PackedScene> &p_scene,
        const godot::NodePath &p_parent_path = godot::NodePath(),
        uint32_t p_default_agent_count = 4u
    );
    /** @brief Removes all registered archetype scene templates. */
    void clear_archetypes();

    /** @brief Returns diagnostics covering attached channels, cell tier counts, and tracked agents. */
    [[nodiscard]] godot::Dictionary get_stats() const;

    // --- IStreamingChannelHandler ---
    [[nodiscard]] uint32_t get_channel_type_hash() const noexcept override {
        return core::STREAMING_CHANNEL_TYPE_AGENTS;
    }

    [[nodiscard]] const char *get_handler_name() const noexcept override {
        return "IdeamGamesAgentStreamingHandler";
    }

    void on_channel_attached(const core::StreamingChannelDescPOD &p_desc, core::MemoryManagerDOD &p_memory) override;
    void on_channel_detached(uint32_t p_channel_id) override;

    void process_requests(
        uint32_t p_channel_id,
        std::span<const core::StreamingRequestPOD> p_requests,
        std::vector<core::StreamingCompletionPOD> &r_completions,
        core::MemoryManagerDOD &p_memory
    ) override;

    void on_frame_render_sync(uint32_t p_channel_id, core::MemoryManagerDOD &p_memory) override;
};

} // namespace ideam::godot_ext
