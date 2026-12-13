#pragma once

/**
 * @file streaming_contract_types.h
 * @brief Pure C++26 header-only ABI contract for generic multi-channel world streaming.
 *
 * @note Lives in Tier 0 (`ideam_foundation`) so Tier 2 sibling packs (`ideam_worldgen`,
 *       `ideam_runtime_sim`, `ideam_presentation`) can implement channel handlers and
 *       pager backends against a shared POD/interface ABI without cross-pack DLL edges.
 */

#include "core/memory/memory_buffer_pod.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

/**
 * @brief Key space used to compute relevance scores between targets and streaming cells.
 */
enum class StreamingKeySpace : uint8_t {
    SPATIAL_2D = 0,
    SPATIAL_3D = 1,
    GRAPH      = 2,
    SCALAR_1D  = 3,
    CUSTOM     = 4
};

/**
 * @brief Residency lifecycle state for a single (cell, channel) pair.
 */
enum class StreamingCellState : uint8_t {
    UNLOADED      = 0,
    QUEUED_LOAD   = 1,
    LOADING       = 2,
    RESIDENT      = 3,
    QUEUED_UNLOAD = 4,
    EVICTING      = 5,
    PROXY         = 6
};

/**
 * @brief Streaming operation emitted by the kernel and acknowledged by handlers/pagers.
 */
enum class StreamingOpKind : uint8_t {
    LOAD             = 0,
    UNLOAD           = 1,
    TIER_UP          = 2,
    TIER_DOWN        = 3,
    PROXY_ACTIVATE   = 4,
    PROXY_DEACTIVATE = 5,
    FLUSH_DIRTY      = 6
};

/**
 * @brief Outcome code returned inside StreamingCompletionPOD.
 */
enum class StreamingStatusCode : uint8_t {
    OK            = 0,
    FAILED        = 1,
    CANCELLED     = 2,
    OUT_OF_BUDGET = 3,
    PAGE_PINNED   = 4,
    NOT_FOUND     = 5
};

/**
 * @brief Bitmask flags configuring a streaming channel's persistence, paging, and editor behavior.
 */
enum StreamingChannelFlags : uint32_t {
    STREAMING_CHANNEL_FLAG_NONE              = 0u,
    STREAMING_CHANNEL_FLAG_PERSISTENT_DIRTY  = 1u << 0,
    STREAMING_CHANNEL_FLAG_ALLOW_PROXY       = 1u << 1,
    STREAMING_CHANNEL_FLAG_ASYNC_PAGER       = 1u << 2,
    STREAMING_CHANNEL_FLAG_EDITOR_MIRROR     = 1u << 3,
    STREAMING_CHANNEL_FLAG_CRITICAL_NO_EVICT = 1u << 4
};

inline constexpr uint32_t STREAMING_MAX_TIERS = 8u;
inline constexpr uint8_t STREAMING_INVALID_TIER = 0xFFu;

inline constexpr const char* STREAMING_KERNEL_SERVICE_ID = "ideam.streaming.kernel";
inline constexpr const char* STREAMING_HANDLER_SERVICE_PREFIX = "ideam.streaming.handler.";

/**
 * @brief Computes a deterministic 32-bit FNV-1a hash for channel type identifiers.
 * @param p_str Null-terminated ASCII string.
 * @return 32-bit FNV-1a hash, or 0 if `p_str` is null.
 */
[[nodiscard]] constexpr uint32_t streaming_fnv1a32(const char* p_str) noexcept {
    if (!p_str) {
        return 0u;
    }
    uint32_t hash = 2166136261u;
    for (size_t i = 0; p_str[i] != '\0'; ++i) {
        hash ^= static_cast<uint8_t>(p_str[i]);
        hash *= 16777619u;
    }
    return hash;
}

inline constexpr uint32_t STREAMING_CHANNEL_TYPE_INSTANCING = streaming_fnv1a32("instancing");
inline constexpr uint32_t STREAMING_CHANNEL_TYPE_PARTICLES  = streaming_fnv1a32("particles");
inline constexpr uint32_t STREAMING_CHANNEL_TYPE_AGENTS     = streaming_fnv1a32("agents");
inline constexpr uint32_t STREAMING_CHANNEL_TYPE_CUSTOM     = streaming_fnv1a32("custom");

/**
 * @brief Generalized cell coordinate key supporting spatial, graph, scalar, and custom key spaces.
 * @note Uses single-precision floats (`scalar_coord`) in this version; a future double-precision
 *       simulation variant may introduce 64-bit coordinate structs.
 */
struct alignas(16) StreamingKeyPOD {
    uint64_t cell_id = 0;
    int32_t coord[3] = {0, 0, 0};
    float scalar_coord = 0.0f;
    uint8_t key_space = static_cast<uint8_t>(StreamingKeySpace::SPATIAL_3D);
    uint8_t flags = 0u;
    uint8_t reserved_u8[2] = {0u, 0u};
    uint32_t reserved_u32 = 0u;
};

/**
 * @brief Generalized streaming focus target (camera, player, timeline cursor, graph node, etc.).
 * @note Uses single-precision floats (`value` and `velocity`) in this version; a future
 *       double-precision simulation variant may introduce 64-bit coordinate structs.
 */
struct alignas(16) StreamingTargetPOD {
    float value[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float velocity[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    uint64_t graph_node_id = 0;
    float weight = 1.0f;
    uint32_t target_id = INVALID_ID;
};

/**
 * @brief Relevance score threshold band with hysteresis for entering/exiting a detail tier.
 */
struct alignas(16) StreamingTierBandPOD {
    float enter_score = 0.0f;
    float exit_score = 0.0f;
    uint16_t tier_index = 0u;
    uint16_t flags = 0u;
    uint32_t reserved = 0u;
};

/**
 * @brief Cache-line-aligned descriptor for a registered streaming payload channel.
 */
struct alignas(64) StreamingChannelDescPOD {
    uint32_t channel_id = INVALID_ID;
    uint32_t channel_type_hash = STREAMING_CHANNEL_TYPE_CUSTOM;
    uint32_t flags = STREAMING_CHANNEL_FLAG_NONE;
    uint32_t max_cells_resident = 256u;
    uint32_t elements_per_cell = 64u;
    uint32_t element_stride = 0u;
    uint32_t page_size_bytes = 65536u;
    uint32_t buffer_id = INVALID_ID;
    uint16_t layout_type = static_cast<uint16_t>(BufferLayoutType::TILED_SOA);
    uint16_t tier_count = 1u;
    uint16_t max_loads_per_tick = 4u;
    uint16_t max_unloads_per_tick = 4u;
    uint16_t max_tier_changes_per_tick = 8u;
    uint16_t priority = 100u;
    uint16_t reserved_u16[2] = {0u, 0u};
    float unload_hysteresis = 0.10f;
    uint32_t reserved_u32[3] = {0u, 0u, 0u};
};

/**
 * @brief Kernel-to-handler/pager streaming operation request queued over a RING buffer.
 */
struct alignas(16) StreamingRequestPOD {
    uint64_t cell_id = 0;
    uint32_t cell_slot = INVALID_ID;
    uint32_t channel_id = INVALID_ID;
    float priority_score = 0.0f;
    uint32_t sequence = 0u;
    uint32_t page_or_tile_index = INVALID_ID;
    uint8_t op_kind = static_cast<uint8_t>(StreamingOpKind::LOAD);
    uint8_t from_tier = STREAMING_INVALID_TIER;
    uint8_t to_tier = 0u;
    uint8_t flags = 0u;
};

/**
 * @brief Handler/pager-to-kernel completion receipt queued over a RING buffer.
 */
struct alignas(16) StreamingCompletionPOD {
    uint64_t cell_id = 0;
    uint32_t cell_slot = INVALID_ID;
    uint32_t channel_id = INVALID_ID;
    uint32_t sequence = 0u;
    uint32_t page_or_tile_index = INVALID_ID;
    uint32_t bytes_transferred = 0u;
    uint8_t op_kind = static_cast<uint8_t>(StreamingOpKind::LOAD);
    uint8_t achieved_tier = 0u;
    uint8_t status_code = static_cast<uint8_t>(StreamingStatusCode::OK);
    uint8_t flags = 0u;
};

static_assert(std::is_trivially_copyable_v<StreamingKeyPOD> && std::is_standard_layout_v<StreamingKeyPOD>);
static_assert(sizeof(StreamingKeyPOD) == 32, "StreamingKeyPOD ABI size must be 32 bytes!");

static_assert(std::is_trivially_copyable_v<StreamingTargetPOD> && std::is_standard_layout_v<StreamingTargetPOD>);
static_assert(sizeof(StreamingTargetPOD) == 48, "StreamingTargetPOD ABI size must be 48 bytes!");

static_assert(std::is_trivially_copyable_v<StreamingTierBandPOD> && std::is_standard_layout_v<StreamingTierBandPOD>);
static_assert(sizeof(StreamingTierBandPOD) == 16, "StreamingTierBandPOD ABI size must be 16 bytes!");

static_assert(std::is_trivially_copyable_v<StreamingChannelDescPOD> && std::is_standard_layout_v<StreamingChannelDescPOD>);
static_assert(sizeof(StreamingChannelDescPOD) == 64, "StreamingChannelDescPOD ABI size must be 64 bytes!");

static_assert(std::is_trivially_copyable_v<StreamingRequestPOD> && std::is_standard_layout_v<StreamingRequestPOD>);
static_assert(sizeof(StreamingRequestPOD) == 32, "StreamingRequestPOD ABI size must be 32 bytes!");

static_assert(std::is_trivially_copyable_v<StreamingCompletionPOD> && std::is_standard_layout_v<StreamingCompletionPOD>);
static_assert(sizeof(StreamingCompletionPOD) == 32, "StreamingCompletionPOD ABI size must be 32 bytes!");

} // namespace ideam::core
