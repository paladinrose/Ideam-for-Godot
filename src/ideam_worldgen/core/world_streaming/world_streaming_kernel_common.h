#pragma once

/**
 * @file world_streaming_kernel_common.h
 * @brief Pure C++26 PODs, constants, Morton/AABB math, hysteresis tier evaluator, and open-addressed
 *        hash helpers for the generic `IdeamWorldStreaming` kernel (`src/ideam_worldgen/core/world_streaming/`).
 *
 * @note Uses single-precision floats in this version; a future double-precision simulation
 *       variant may introduce 64-bit world coordinate PODs.
 */

#include "core/streaming/streaming_contract_types.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace ideam::core {

inline constexpr uint32_t WS_MAX_CHANNELS = 16u;
inline constexpr uint32_t WS_MAX_TARGETS  = 16u;

inline constexpr uint32_t WS_CELL_FLAG_ACTIVE       = 1u << 0;
inline constexpr uint8_t  WS_STATE_FLAG_DIRTY       = 1u << 0;
inline constexpr uint8_t  WS_STATE_FLAG_PINNED      = 1u << 1;
inline constexpr uint8_t  WS_STATE_FLAG_CUSTOM_SCORE = 1u << 2;

/**
 * @brief Kernel-wide configuration POD uploaded to `WorldStreamingBufferSlot::CONFIG_POD`.
 * @note Uses single-precision floats (`cell_size`, `world_origin`) in this version;
 *       a future double-precision simulation variant may introduce 64-bit world coordinates.
 */
struct alignas(64) WorldStreamingKernelConfigPOD {
    float cell_size[3]                 = {64.0f, 64.0f, 64.0f};
    float world_origin[3]              = {0.0f, 0.0f, 0.0f};
    float prefetch_seconds             = 0.5f;
    float default_unload_hysteresis    = 0.10f;
    uint32_t max_total_loads_per_tick  = 8u;
    uint32_t max_total_unloads_per_tick = 8u;
    uint32_t max_total_tier_changes_per_tick = 16u;
    uint32_t frame_index               = 0u;
    uint32_t active_cell_count         = 0u;
    uint32_t hash_bucket_mask          = 0u;
    uint8_t key_space                  = static_cast<uint8_t>(StreamingKeySpace::SPATIAL_3D);
    uint8_t partition_dims             = 3u;
    uint8_t active_channel_count       = 0u;
    uint8_t active_target_count        = 0u;
    uint32_t reserved                  = 0u;
};

/**
 * @brief Registered streaming cell record combining generalized key, spatial bounds, and target relevance.
 */
struct alignas(64) StreamingCellRecordPOD {
    StreamingKeyPOD key{};
    float aabb_min[3]           = {0.0f, 0.0f, 0.0f};
    float aabb_max[3]           = {0.0f, 0.0f, 0.0f};
    float best_relevance_score  = 1.0e9f;
    uint32_t cell_flags         = 0u;
};

/**
 * @brief Open-addressed power-of-two hash table bucket mapping `cell_id` -> `cell_slot`.
 */
struct alignas(16) StreamingHashBucketPOD {
    uint64_t cell_id   = 0ULL;
    uint32_t cell_slot = INVALID_ID;
    uint32_t occupied  = 0u;
};

/**
 * @brief Per-(cell, channel) residency, detail tier, page/tile slot, and budget tracking record.
 */
struct alignas(16) StreamingCellChannelStatePOD {
    uint64_t cell_id            = 0ULL;
    uint32_t page_or_tile_slot  = INVALID_ID;
    uint32_t last_touched_frame = 0u;
    float relevance_score       = 1.0e9f;
    uint32_t pending_sequence   = 0u;
    uint8_t state               = static_cast<uint8_t>(StreamingCellState::UNLOADED);
    uint8_t current_tier        = STREAMING_INVALID_TIER;
    uint8_t target_tier         = STREAMING_INVALID_TIER;
    uint8_t flags               = 0u;
    uint32_t reserved           = 0u;
};

static_assert(std::is_trivially_copyable_v<WorldStreamingKernelConfigPOD> && std::is_standard_layout_v<WorldStreamingKernelConfigPOD>);
static_assert(sizeof(WorldStreamingKernelConfigPOD) == 64, "WorldStreamingKernelConfigPOD must be 64 bytes!");

static_assert(std::is_trivially_copyable_v<StreamingCellRecordPOD> && std::is_standard_layout_v<StreamingCellRecordPOD>);
static_assert(sizeof(StreamingCellRecordPOD) == 64, "StreamingCellRecordPOD must be 64 bytes!");

static_assert(std::is_trivially_copyable_v<StreamingHashBucketPOD> && std::is_standard_layout_v<StreamingHashBucketPOD>);
static_assert(sizeof(StreamingHashBucketPOD) == 16, "StreamingHashBucketPOD must be 16 bytes!");

static_assert(std::is_trivially_copyable_v<StreamingCellChannelStatePOD> && std::is_standard_layout_v<StreamingCellChannelStatePOD>);
static_assert(sizeof(StreamingCellChannelStatePOD) == 32, "StreamingCellChannelStatePOD must be 32 bytes!");

/** @brief Spreads the lower 21 bits of `p_v` so every bit occupies a 3-bit stride for Morton encoding. */
[[nodiscard]] constexpr uint64_t ws_morton_part1by2(uint32_t p_v) noexcept {
    uint64_t x = static_cast<uint64_t>(p_v & 0x1FFFFFu);
    x = (x | (x << 32)) & 0x1F00000000FFFFULL;
    x = (x | (x << 16)) & 0x1F0000FF0000FFULL;
    x = (x | (x << 8))  & 0x100F00F00F00F00FULL;
    x = (x | (x << 4))  & 0x10C30C30C30C30C3ULL;
    x = (x | (x << 2))  & 0x1249249249249249ULL;
    return x;
}

/** @brief Compacts every 3rd bit of a 64-bit Morton code back into a 21-bit integer. */
[[nodiscard]] constexpr uint32_t ws_morton_compact1by2(uint64_t p_x) noexcept {
    uint64_t x = p_x & 0x1249249249249249ULL;
    x = (x ^ (x >> 2))  & 0x10C30C30C30C30C3ULL;
    x = (x ^ (x >> 4))  & 0x100F00F00F00F00FULL;
    x = (x ^ (x >> 8))  & 0x1F0000FF0000FFULL;
    x = (x ^ (x >> 16)) & 0x1F00000000FFFFULL;
    x = (x ^ (x >> 32)) & 0x1FFFFFULL;
    return static_cast<uint32_t>(x);
}

/** @brief Encodes signed 3D chunk coordinates into a 63-bit Morton code (21 bits/axis, signed bias 1<<20). */
[[nodiscard]] constexpr uint64_t ws_morton_encode3(int32_t p_x, int32_t p_y, int32_t p_z) noexcept {
    constexpr int32_t BIAS = 1 << 20;
    const uint32_t ux = static_cast<uint32_t>(p_x + BIAS) & 0x1FFFFFu;
    const uint32_t uy = static_cast<uint32_t>(p_y + BIAS) & 0x1FFFFFu;
    const uint32_t uz = static_cast<uint32_t>(p_z + BIAS) & 0x1FFFFFu;
    return ws_morton_part1by2(ux) | (ws_morton_part1by2(uy) << 1u) | (ws_morton_part1by2(uz) << 2u);
}

/** @brief Decodes a 63-bit Morton code back into signed 3D chunk coordinates. */
constexpr void ws_morton_decode3(uint64_t p_code, int32_t& r_x, int32_t& r_y, int32_t& r_z) noexcept {
    constexpr int32_t BIAS = 1 << 20;
    r_x = static_cast<int32_t>(ws_morton_compact1by2(p_code)) - BIAS;
    r_y = static_cast<int32_t>(ws_morton_compact1by2(p_code >> 1u)) - BIAS;
    r_z = static_cast<int32_t>(ws_morton_compact1by2(p_code >> 2u)) - BIAS;
}

/** @brief Computes the world-space AABB for a cell at integer `p_coord` given cell size and origin. */
constexpr void ws_compute_cell_aabb(
    const int32_t p_coord[3],
    const float p_cell_size[3],
    const float p_origin[3],
    float r_min[3],
    float r_max[3]
) noexcept {
    for (int i = 0; i < 3; ++i) {
        const float min_v = p_origin[i] + static_cast<float>(p_coord[i]) * p_cell_size[i];
        r_min[i] = min_v;
        r_max[i] = min_v + p_cell_size[i];
    }
}

/**
 * @brief Computes Euclidean distance from point `p_pos` to an AABB (XZ plane when `p_dims == 2`, XYZ when `p_dims == 3`).
 */
[[nodiscard]] inline float ws_aabb_distance(
    const float p_pos[3],
    const float p_min[3],
    const float p_max[3],
    uint8_t p_dims
) noexcept {
    float dist_sq = 0.0f;
    const auto accum_axis = [&](int p_axis) {
        const float v = p_pos[p_axis];
        if (v < p_min[p_axis]) {
            const float d = p_min[p_axis] - v;
            dist_sq += d * d;
        } else if (v > p_max[p_axis]) {
            const float d = v - p_max[p_axis];
            dist_sq += d * d;
        }
    };
    accum_axis(0);
    if (p_dims >= 3u) {
        accum_axis(1);
    }
    accum_axis(2);
    return std::sqrt(dist_sq);
}

/**
 * @brief Evaluates the desired detail tier from a relevance score (smaller score = higher relevance)
 *        using per-tier enter/exit hysteresis thresholds.
 * @return Tier index `[0, p_band_count)`, or `STREAMING_INVALID_TIER` if outside all bands.
 */
[[nodiscard]] inline uint8_t ws_evaluate_tier_with_hysteresis(
    float p_score,
    uint8_t p_current_tier,
    const StreamingTierBandPOD* p_bands,
    uint32_t p_band_count
) noexcept {
    if (!p_bands || p_band_count == 0u) {
        return STREAMING_INVALID_TIER;
    }

    const uint32_t count = std::min<uint32_t>(p_band_count, STREAMING_MAX_TIERS);
    for (uint32_t i = 0; i < count; ++i) {
        const StreamingTierBandPOD& band = p_bands[i];
        const float threshold = (p_current_tier != STREAMING_INVALID_TIER && p_current_tier <= i)
            ? std::max(band.enter_score, band.exit_score)
            : band.enter_score;
        if (p_score <= threshold) {
            return static_cast<uint8_t>(band.tier_index);
        }
    }
    return STREAMING_INVALID_TIER;
}

/** @brief 64-bit SplitMix finalizer hash for arbitrary `uint64_t` cell keys. */
[[nodiscard]] constexpr uint64_t ws_hash_cell_id(uint64_t p_cell_id) noexcept {
    uint64_t z = p_cell_id + 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30u)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27u)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31u);
}

/**
 * @brief Probes an open-addressed power-of-two `StreamingHashBucketPOD` table for `p_cell_id`.
 * @return Matching `cell_slot`, or `INVALID_ID` if absent.
 */
[[nodiscard]] inline uint32_t ws_hash_probe(
    const StreamingHashBucketPOD* p_buckets,
    uint32_t p_bucket_mask,
    uint64_t p_cell_id
) noexcept {
    if (!p_buckets || p_bucket_mask == 0u) {
        return INVALID_ID;
    }
    const uint32_t capacity = p_bucket_mask + 1u;
    uint32_t idx = static_cast<uint32_t>(ws_hash_cell_id(p_cell_id)) & p_bucket_mask;
    for (uint32_t probe = 0; probe < capacity; ++probe) {
        const StreamingHashBucketPOD& b = p_buckets[idx];
        if (b.occupied == 0u) {
            return INVALID_ID;
        }
        if (b.cell_id == p_cell_id) {
            return b.cell_slot;
        }
        idx = (idx + 1u) & p_bucket_mask;
    }
    return INVALID_ID;
}

} // namespace ideam::core
