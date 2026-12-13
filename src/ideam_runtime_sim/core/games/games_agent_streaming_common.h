#pragma once

/**
 * @file games_agent_streaming_common.h
 * @brief Pure C++26 PODs and tier-mapping helpers for agent representation-tier streaming
 *        against the Tier 0 `ideam_foundation/core/streaming/` D1.5a2 contract.
 *
 * Strictly isolated from `godot_cpp` so `core/games/` compiles cleanly under `pure_core_env`.
 */

#include "core/memory/memory_common.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

/**
 * @brief Three-tier representation ladder for streamed game agents.
 */
enum class AgentStreamingTier : uint8_t {
    SOA_ARCHETYPE  = 0, ///< Tier 0: Pure SoA statistical/DOD archetype rows (`SIM_TIER_PURE_DOD`).
    AOS_ENTITY     = 1, ///< Tier 1: Compact AoS `AgentStreamingEntityPOD` records (`SIM_TIER_DOD_RENDERED`).
    NODE_HIERARCHY = 2  ///< Tier 2: Full live Godot `GameAgent` SceneTree hierarchy (`SIM_TIER_HYBRID_SYNCED`).
};

/**
 * @brief Bitflags for `AgentStreamingEntityPOD` residency and dirty tracking.
 */
enum AgentStreamingEntityFlags : uint8_t {
    AGENT_STREAM_FLAG_NONE        = 0u,
    AGENT_STREAM_FLAG_ACTIVE      = 1u << 0,
    AGENT_STREAM_FLAG_DIRTY       = 1u << 1,
    AGENT_STREAM_FLAG_PROXY_ONLY  = 1u << 2,
    AGENT_STREAM_FLAG_NODE_OWNED  = 1u << 3
};

/**
 * @brief Cache-line-aligned AoS record representing a streamed agent across representation tiers (64 bytes).
 */
struct alignas(64) AgentStreamingEntityPOD {
    uint64_t cell_id          = 0ULL;     ///< Owning streaming cell identifier.
    uint64_t godot_object_id  = 0ULL;     ///< Bound Godot `GameAgent` ObjectID (0 when pure DOD/AoS).
    float position[3]         = {0.0f, 0.0f, 0.0f}; ///< World-space position (single precision).
    float yaw_radians         = 0.0f;     ///< World-space yaw orientation in radians.
    uint32_t entity_slot      = INVALID_ID; ///< Slot index inside `GameDOD` EntityHierarchyBuffer.
    uint32_t archetype_id     = 0u;       ///< Archetype/prefab registry key.
    uint32_t archetype_mask   = 0u;       ///< `EntityArchetypeMask` bits.
    int32_t board_partition_id = -1;      ///< Owning `GameBoard` partition ID (-1 if global).
    uint8_t representation_tier = static_cast<uint8_t>(AgentStreamingTier::SOA_ARCHETYPE);
    uint8_t flags             = AGENT_STREAM_FLAG_NONE;
    uint8_t reserved_u8[2]    = {0u, 0u};
    uint32_t generation       = 1u;       ///< Generation counter guarding recycled slots.
    uint32_t reserved_u32[2]  = {0u, 0u};
};

static_assert(std::is_trivially_copyable_v<AgentStreamingEntityPOD> && std::is_standard_layout_v<AgentStreamingEntityPOD>,
              "AgentStreamingEntityPOD must be trivially copyable and standard layout.");
static_assert(sizeof(AgentStreamingEntityPOD) == 64, "AgentStreamingEntityPOD must be 64 bytes.");
static_assert(alignof(AgentStreamingEntityPOD) == 64, "AgentStreamingEntityPOD must be 64-byte aligned.");

/**
 * @brief Per-(cell, archetype) statistical summary used in `SOA_ARCHETYPE` tier (32 bytes).
 */
struct alignas(32) AgentArchetypeCellSummaryPOD {
    uint64_t cell_id      = 0ULL; ///< Owning streaming cell identifier.
    uint32_t archetype_id = 0u;   ///< Archetype identifier.
    uint32_t agent_count  = 0u;   ///< Number of logical agents represented in this cell.
    float centroid[3]     = {0.0f, 0.0f, 0.0f}; ///< Spatial centroid of the archetype cluster.
    uint8_t current_tier  = static_cast<uint8_t>(AgentStreamingTier::SOA_ARCHETYPE);
    uint8_t flags         = AGENT_STREAM_FLAG_NONE;
    uint16_t reserved     = 0u;
};

static_assert(std::is_trivially_copyable_v<AgentArchetypeCellSummaryPOD> && std::is_standard_layout_v<AgentArchetypeCellSummaryPOD>,
              "AgentArchetypeCellSummaryPOD must be trivially copyable and standard layout.");
static_assert(sizeof(AgentArchetypeCellSummaryPOD) == 32, "AgentArchetypeCellSummaryPOD must be 32 bytes.");
static_assert(alignof(AgentArchetypeCellSummaryPOD) == 32, "AgentArchetypeCellSummaryPOD must be 32-byte aligned.");

/**
 * @brief Maps a generic streaming kernel detail tier index (`0..7`) onto `AgentStreamingTier`.
 *        Tier 0 in the kernel represents highest detail (`NODE_HIERARCHY`); higher bands demote to AoS/SoA.
 */
[[nodiscard]] constexpr AgentStreamingTier map_streaming_tier_to_agent_tier(uint8_t p_kernel_tier) noexcept {
    if (p_kernel_tier == 0u) {
        return AgentStreamingTier::NODE_HIERARCHY;
    }
    if (p_kernel_tier == 1u) {
        return AgentStreamingTier::AOS_ENTITY;
    }
    return AgentStreamingTier::SOA_ARCHETYPE;
}

/**
 * @brief Maps `AgentStreamingTier` to the corresponding `EntitySimulationTier` value (`0..3`).
 */
[[nodiscard]] constexpr uint8_t map_agent_tier_to_sim_tier(AgentStreamingTier p_tier) noexcept {
    switch (p_tier) {
        case AgentStreamingTier::NODE_HIERARCHY:
            return 2u; // SIM_TIER_HYBRID_SYNCED
        case AgentStreamingTier::AOS_ENTITY:
            return 1u; // SIM_TIER_DOD_RENDERED
        case AgentStreamingTier::SOA_ARCHETYPE:
        default:
            return 0u; // SIM_TIER_PURE_DOD
    }
}

} // namespace ideam::core
