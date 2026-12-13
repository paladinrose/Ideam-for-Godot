#pragma once

/**
 * @file world_streaming_dod_common.h
 * @brief DOD buffer slot table, pipeline stage flags, and capacity budgets for `IdeamWorldStreaming`
 *        (`src/ideam_worldgen/core/world_streaming/`).
 *
 * @note Include only from task logic headers and `godot/` translation units; never include from
 *       `.cpp` units compiled under `pure_core_env`.
 */

#include "core/memory/memory_buffer_pod.h"
#include "core/memory/memory_common.h"
#include "core/streaming/streaming_contract_types.h"
#include "core/world_streaming/world_streaming_kernel_common.h"
#include "core/world_streaming/world_streaming_render_common.h"
#include "core/worldgen_dod_common.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

namespace ideam::core {

/** @brief Stage flags for `WorldStreamingDOD` kernel (`WS1..WS4`) and render (`WS5..WS8`) pipelines. */
enum WorldStreamingPipelineStageFlags : uint32_t {
    WS_STAGE_NONE                         = 0u,
    WS_STAGE_1_CELL_HASH_PARTITION        = 1u << 0, ///< WS1: Rebuild open-addressed `cell_id -> slot` hash table.
    WS_STAGE_2_TARGET_RELEVANCE_SCORE     = 1u << 1, ///< WS2: Compute relevance across active targets & key space.
    WS_STAGE_3_CHANNEL_RESIDENCY_EVAL     = 1u << 2, ///< WS3: Hysteresis tier selection & target state transitions.
    WS_STAGE_4_REQUEST_BUDGET_QUEUE       = 1u << 3, ///< WS4: Budgeted priority push into `REQUEST_RING`.
    WS_STAGE_5_HLOD_CLUSTER_AGGREGATE     = 1u << 4, ///< WS5: Aggregate child cell residency into `HLODClusterPOD` state.
    WS_STAGE_6_INSTANCE_FRUSTUM_CULL      = 1u << 5, ///< WS6: Frustum & distance cull active instances.
    WS_STAGE_7_INSTANCE_BATCH_PACK        = 1u << 6, ///< WS7: Pack visible `InstanceTransformPOD` into MultiMesh floats.
    WS_STAGE_8_PARTICLE_LOD_EVAL          = 1u << 7, ///< WS8: Evaluate particle emitter tier, prewarm, and active budget.

    WS_STAGE_KERNEL_PIPELINE_MASK =
        WS_STAGE_1_CELL_HASH_PARTITION |
        WS_STAGE_2_TARGET_RELEVANCE_SCORE |
        WS_STAGE_3_CHANNEL_RESIDENCY_EVAL |
        WS_STAGE_4_REQUEST_BUDGET_QUEUE,

    WS_STAGE_RENDER_PIPELINE_MASK =
        WS_STAGE_5_HLOD_CLUSTER_AGGREGATE |
        WS_STAGE_6_INSTANCE_FRUSTUM_CULL |
        WS_STAGE_7_INSTANCE_BATCH_PACK |
        WS_STAGE_8_PARTICLE_LOD_EVAL,

    WS_STAGE_ALL_MASK = WS_STAGE_KERNEL_PIPELINE_MASK | WS_STAGE_RENDER_PIPELINE_MASK
};

using WorldStreamingNodeExecutionConfig = DomainNodeExecutionConfig<WS_STAGE_ALL_MASK>;
using WorldStreamingStageAnchor         = DomainStageAnchor;
using WorldStreamingPipelineTopology    = DomainPipelineTopology<8>;

/** @brief Capacity budget categories for `WorldStreamingDOD` kernel buffer allocation. */
enum class WorldStreamingCapacityKind : uint8_t {
    MAX_CONFIG = 0,
    MAX_CELLS,
    MAX_TARGETS,
    MAX_CHANNELS,
    MAX_TIER_BANDS,
    MAX_CELL_CHANNEL_STATES,
    MAX_HASH_BUCKETS,
    MAX_GRAPH_EDGES,
    MAX_RING_ENTRIES,
    COUNT
};

/** @brief Element capacity limits for staging `WorldStreamingDOD` kernel buffers. */
struct WorldStreamingBufferCapacities {
    int64_t max_cells        = 4096;
    int64_t max_targets      = 16;
    int64_t max_channels     = 16;
    int64_t max_tier_bands   = 128;
    int64_t max_hash_buckets = 8192;
    int64_t max_graph_edges  = 16384;
    int64_t max_ring_entries = 512;

    [[nodiscard]] constexpr int64_t resolve(WorldStreamingCapacityKind p_kind) const noexcept {
        switch (p_kind) {
            case WorldStreamingCapacityKind::MAX_CONFIG:              return 1;
            case WorldStreamingCapacityKind::MAX_CELLS:               return std::max<int64_t>(1, max_cells);
            case WorldStreamingCapacityKind::MAX_TARGETS:             return std::max<int64_t>(1, max_targets);
            case WorldStreamingCapacityKind::MAX_CHANNELS:            return std::max<int64_t>(1, max_channels);
            case WorldStreamingCapacityKind::MAX_TIER_BANDS:          return std::max<int64_t>(1, max_tier_bands);
            case WorldStreamingCapacityKind::MAX_CELL_CHANNEL_STATES: return std::max<int64_t>(1, max_cells) * std::max<int64_t>(1, max_channels);
            case WorldStreamingCapacityKind::MAX_HASH_BUCKETS:        return std::max<int64_t>(16, max_hash_buckets);
            case WorldStreamingCapacityKind::MAX_GRAPH_EDGES:         return std::max<int64_t>(1, max_graph_edges);
            case WorldStreamingCapacityKind::MAX_RING_ENTRIES:        return std::max<int64_t>(16, max_ring_entries);
            default:                                                  return 64;
        }
    }
};

/** @brief Fixed 12-slot kernel buffer manifest for `WorldStreamingDOD`. */
enum class WorldStreamingBufferSlot : uint8_t {
    CONFIG_POD              = 0,  ///< `WorldStreamingKernelConfigPOD` (64B)
    CELL_RECORD_POD         = 1,  ///< `StreamingCellRecordPOD` (64B)
    TARGET_POD              = 2,  ///< `StreamingTargetPOD` (48B)
    CHANNEL_DESC_POD        = 3,  ///< `StreamingChannelDescPOD` (64B)
    TIER_BAND_POD           = 4,  ///< `StreamingTierBandPOD` (16B)
    CELL_CHANNEL_STATE_POD  = 5,  ///< `StreamingCellChannelStatePOD` (32B)
    HASH_BUCKET_POD         = 6,  ///< `StreamingHashBucketPOD` (16B)
    GRAPH_ADJ_OFFSETS       = 7,  ///< `uint32_t` CSR offsets (`max_cells + 1` elements)
    GRAPH_ADJ_NEIGHBORS     = 8,  ///< `uint32_t` CSR neighbor slots
    CUSTOM_RELEVANCE_FLOATS = 9,  ///< `float` external relevance scores for `CUSTOM` key space
    REQUEST_RING            = 10, ///< `StreamingRequestPOD` (`BufferLayoutType::RING`)
    COMPLETION_RING         = 11, ///< `StreamingCompletionPOD` (`BufferLayoutType::RING`)
    COUNT                   = 12
};

/** @brief Buffer allocation metadata entry for `WS_BUFFER_SPECS`. */
struct WorldStreamingBufferSpec {
    WorldStreamingBufferSlot   slot;
    std::string_view           buffer_name;
    std::string_view           group_name;
    BufferLayoutType           layout;
    DataType                   data_type;
    size_t                     element_bytes;
    WorldStreamingCapacityKind capacity_kind;
};

inline constexpr std::array<WorldStreamingBufferSpec, static_cast<size_t>(WorldStreamingBufferSlot::COUNT)>
WS_BUFFER_SPECS = {{
    { WorldStreamingBufferSlot::CONFIG_POD,              "WS_ConfigPOD",             "WS_Kernel",  BufferLayoutType::FLAT, DataType::BYTE,    sizeof(WorldStreamingKernelConfigPOD),  WorldStreamingCapacityKind::MAX_CONFIG },
    { WorldStreamingBufferSlot::CELL_RECORD_POD,         "WS_CellRecordPOD",         "WS_Kernel",  BufferLayoutType::FLAT, DataType::BYTE,    sizeof(StreamingCellRecordPOD),         WorldStreamingCapacityKind::MAX_CELLS },
    { WorldStreamingBufferSlot::TARGET_POD,              "WS_TargetPOD",             "WS_Kernel",  BufferLayoutType::FLAT, DataType::BYTE,    sizeof(StreamingTargetPOD),             WorldStreamingCapacityKind::MAX_TARGETS },
    { WorldStreamingBufferSlot::CHANNEL_DESC_POD,        "WS_ChannelDescPOD",        "WS_Kernel",  BufferLayoutType::FLAT, DataType::BYTE,    sizeof(StreamingChannelDescPOD),        WorldStreamingCapacityKind::MAX_CHANNELS },
    { WorldStreamingBufferSlot::TIER_BAND_POD,           "WS_TierBandPOD",           "WS_Kernel",  BufferLayoutType::FLAT, DataType::BYTE,    sizeof(StreamingTierBandPOD),           WorldStreamingCapacityKind::MAX_TIER_BANDS },
    { WorldStreamingBufferSlot::CELL_CHANNEL_STATE_POD,  "WS_CellChannelStatePOD",   "WS_State",   BufferLayoutType::FLAT, DataType::BYTE,    sizeof(StreamingCellChannelStatePOD),   WorldStreamingCapacityKind::MAX_CELL_CHANNEL_STATES },
    { WorldStreamingBufferSlot::HASH_BUCKET_POD,         "WS_HashBucketPOD",         "WS_Kernel",  BufferLayoutType::FLAT, DataType::BYTE,    sizeof(StreamingHashBucketPOD),         WorldStreamingCapacityKind::MAX_HASH_BUCKETS },
    { WorldStreamingBufferSlot::GRAPH_ADJ_OFFSETS,       "WS_GraphAdjOffsets",       "WS_Graph",   BufferLayoutType::FLAT, DataType::INT32,   sizeof(uint32_t),                       WorldStreamingCapacityKind::MAX_CELLS },
    { WorldStreamingBufferSlot::GRAPH_ADJ_NEIGHBORS,     "WS_GraphAdjNeighbors",     "WS_Graph",   BufferLayoutType::FLAT, DataType::INT32,   sizeof(uint32_t),                       WorldStreamingCapacityKind::MAX_GRAPH_EDGES },
    { WorldStreamingBufferSlot::CUSTOM_RELEVANCE_FLOATS, "WS_CustomRelevanceFloats", "WS_State",   BufferLayoutType::FLAT, DataType::FLOAT32, sizeof(float),                          WorldStreamingCapacityKind::MAX_CELLS },
    { WorldStreamingBufferSlot::REQUEST_RING,            "WS_RequestRing",           "WS_Queues",  BufferLayoutType::RING, DataType::BYTE,    sizeof(StreamingRequestPOD),            WorldStreamingCapacityKind::MAX_RING_ENTRIES },
    { WorldStreamingBufferSlot::COMPLETION_RING,         "WS_CompletionRing",        "WS_Queues",  BufferLayoutType::RING, DataType::BYTE,    sizeof(StreamingCompletionPOD),         WorldStreamingCapacityKind::MAX_RING_ENTRIES }
}};

consteval bool validate_ws_buffer_specs() {
    for (size_t i = 0; i < WS_BUFFER_SPECS.size(); ++i) {
        if (static_cast<size_t>(WS_BUFFER_SPECS[i].slot) != i) return false;
        if (WS_BUFFER_SPECS[i].element_bytes == 0) return false;
    }
    return true;
}
static_assert(validate_ws_buffer_specs(), "WS_BUFFER_SPECS must align 1:1 with WorldStreamingBufferSlot!");

using WorldStreamingBufferManifest = DomainBufferManifest<WorldStreamingBufferSlot>;

/** @brief Capacity budget categories for `WorldStreamingDOD` instancing, HLOD & particle buffers (`D1.5c`). */
enum class WorldStreamingRenderCapacityKind : uint8_t {
    MAX_HLOD_CLUSTERS = 0,
    MAX_INSTANCES,
    MAX_INSTANCE_POOLS,
    MAX_FRUSTUMS,
    MAX_BATCH_FLOATS,
    MAX_PARTICLE_EMITTERS,
    MAX_PARTICLE_POOLS,
    COUNT
};

/** @brief Element capacity limits for optional render-channel DOD buffers. */
struct WorldStreamingRenderCapacities {
    int64_t max_hlod_clusters     = 512;
    int64_t max_instances         = 8192;
    int64_t max_instance_pools    = 32;
    int64_t max_particle_emitters = 256;
    int64_t max_particle_pools    = 32;

    [[nodiscard]] constexpr int64_t resolve(WorldStreamingRenderCapacityKind p_kind) const noexcept {
        switch (p_kind) {
            case WorldStreamingRenderCapacityKind::MAX_HLOD_CLUSTERS:     return std::max<int64_t>(1, max_hlod_clusters);
            case WorldStreamingRenderCapacityKind::MAX_INSTANCES:         return std::max<int64_t>(1, max_instances);
            case WorldStreamingRenderCapacityKind::MAX_INSTANCE_POOLS:    return std::max<int64_t>(1, max_instance_pools);
            case WorldStreamingRenderCapacityKind::MAX_FRUSTUMS:          return 1;
            case WorldStreamingRenderCapacityKind::MAX_BATCH_FLOATS:      return std::max<int64_t>(1, max_instances) * 12;
            case WorldStreamingRenderCapacityKind::MAX_PARTICLE_EMITTERS: return std::max<int64_t>(1, max_particle_emitters);
            case WorldStreamingRenderCapacityKind::MAX_PARTICLE_POOLS:    return std::max<int64_t>(1, max_particle_pools);
            default:                                                      return 64;
        }
    }
};

/** @brief Fixed 8-slot render buffer manifest for instancing, HLOD, frustum culling & particles. */
enum class WorldStreamingRenderBufferSlot : uint8_t {
    HLOD_CLUSTER_POD         = 0, ///< `HLODClusterPOD` (64B)
    INSTANCE_TRANSFORM_POD   = 1, ///< `InstanceTransformPOD` (64B)
    INSTANCE_POOL_POD        = 2, ///< `InstancePoolPOD` (64B)
    FRUSTUM_POD              = 3, ///< `StreamingFrustumPOD` (112B)
    INSTANCE_VISIBLE_INDICES = 4, ///< `uint32_t` visible instance indices after WS6 frustum cull
    INSTANCE_BATCH_FLOATS    = 5, ///< `float` MultiMesh 3x4 upload floats packed by WS7
    PARTICLE_EMITTER_POD     = 6, ///< `ParticleEmitterPOD` (64B)
    PARTICLE_POOL_POD        = 7, ///< `ParticlePoolPOD` (64B)
    COUNT                    = 8
};

/** @brief Buffer allocation metadata entry for `WS_RENDER_BUFFER_SPECS`. */
struct WorldStreamingRenderBufferSpec {
    WorldStreamingRenderBufferSlot   slot;
    std::string_view                 buffer_name;
    std::string_view                 group_name;
    BufferLayoutType                 layout;
    DataType                         data_type;
    size_t                           element_bytes;
    WorldStreamingRenderCapacityKind capacity_kind;
};

inline constexpr std::array<WorldStreamingRenderBufferSpec, static_cast<size_t>(WorldStreamingRenderBufferSlot::COUNT)>
WS_RENDER_BUFFER_SPECS = {{
    { WorldStreamingRenderBufferSlot::HLOD_CLUSTER_POD,         "WS_HLODClusterPOD",        "WS_Render", BufferLayoutType::FLAT, DataType::BYTE,    sizeof(HLODClusterPOD),       WorldStreamingRenderCapacityKind::MAX_HLOD_CLUSTERS },
    { WorldStreamingRenderBufferSlot::INSTANCE_TRANSFORM_POD,   "WS_InstanceTransformPOD",  "WS_Render", BufferLayoutType::FLAT, DataType::BYTE,    sizeof(InstanceTransformPOD), WorldStreamingRenderCapacityKind::MAX_INSTANCES },
    { WorldStreamingRenderBufferSlot::INSTANCE_POOL_POD,        "WS_InstancePoolPOD",       "WS_Render", BufferLayoutType::FLAT, DataType::BYTE,    sizeof(InstancePoolPOD),      WorldStreamingRenderCapacityKind::MAX_INSTANCE_POOLS },
    { WorldStreamingRenderBufferSlot::FRUSTUM_POD,              "WS_FrustumPOD",            "WS_Render", BufferLayoutType::FLAT, DataType::BYTE,    sizeof(StreamingFrustumPOD),  WorldStreamingRenderCapacityKind::MAX_FRUSTUMS },
    { WorldStreamingRenderBufferSlot::INSTANCE_VISIBLE_INDICES, "WS_InstanceVisibleIdx",    "WS_Render", BufferLayoutType::FLAT, DataType::INT32,   sizeof(uint32_t),             WorldStreamingRenderCapacityKind::MAX_INSTANCES },
    { WorldStreamingRenderBufferSlot::INSTANCE_BATCH_FLOATS,    "WS_InstanceBatchFloats",   "WS_Render", BufferLayoutType::FLAT, DataType::FLOAT32, sizeof(float),                WorldStreamingRenderCapacityKind::MAX_BATCH_FLOATS },
    { WorldStreamingRenderBufferSlot::PARTICLE_EMITTER_POD,     "WS_ParticleEmitterPOD",    "WS_Render", BufferLayoutType::FLAT, DataType::BYTE,    sizeof(ParticleEmitterPOD),   WorldStreamingRenderCapacityKind::MAX_PARTICLE_EMITTERS },
    { WorldStreamingRenderBufferSlot::PARTICLE_POOL_POD,        "WS_ParticlePoolPOD",       "WS_Render", BufferLayoutType::FLAT, DataType::BYTE,    sizeof(ParticlePoolPOD),      WorldStreamingRenderCapacityKind::MAX_PARTICLE_POOLS }
}};

consteval bool validate_ws_render_buffer_specs() {
    for (size_t i = 0; i < WS_RENDER_BUFFER_SPECS.size(); ++i) {
        if (static_cast<size_t>(WS_RENDER_BUFFER_SPECS[i].slot) != i) return false;
        if (WS_RENDER_BUFFER_SPECS[i].element_bytes == 0) return false;
    }
    return true;
}
static_assert(validate_ws_render_buffer_specs(), "WS_RENDER_BUFFER_SPECS must align 1:1 with WorldStreamingRenderBufferSlot!");

using WorldStreamingRenderBufferManifest = DomainBufferManifest<WorldStreamingRenderBufferSlot>;

} // namespace ideam::core
