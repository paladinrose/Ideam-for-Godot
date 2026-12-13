#pragma once

/**
 * @file world_streaming_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamWorldStreaming` (`ideam_worldgen`).
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *WORLD_STREAMING_TASK_DOMAIN_NAME   = "IdeamWorldStreaming";
inline constexpr const char *WORLD_STREAMING_TASK_MANIFEST_PATH = "res://addons/ideam_worldgen/resources/world_streaming_task_manifest.tres";
inline constexpr int WORLD_STREAMING_TASK_MANIFEST_VERSION      = 1;

/** @brief Stable logic IDs for `IdeamWorldStreaming` Metadata tasks. */
enum class WorldStreamingMetadataLogicId : uint32_t {
    CELL_HASH_PARTITION    = 0,
    TARGET_RELEVANCE_SCORE = 1,
    COUNT                  = 2
};

/** @brief Stable logic IDs for `IdeamWorldStreaming` Query tasks. */
enum class WorldStreamingQueryLogicId : uint32_t {
    REQUEST_BUDGET_QUEUE   = 0,
    INSTANCE_FRUSTUM_CULL  = 1,
    COUNT                  = 2
};

/** @brief Stable logic IDs for `IdeamWorldStreaming` Transform tasks. */
enum class WorldStreamingTransformLogicId : uint32_t {
    CHANNEL_RESIDENCY_EVAL = 0,
    HLOD_CLUSTER_AGGREGATE = 1,
    INSTANCE_BATCH_PACK    = 2,
    PARTICLE_LOD_EVAL      = 3,
    COUNT                  = 4
};

/** @brief Registers the `"IdeamWorldStreaming"` domain pack, UI generators, and runtime task factories. */
void register_world_streaming_task_domain();

/** @brief Unregisters `"IdeamWorldStreaming"` callbacks from `ideam::core::IdeamTaskRegistry`. */
void unregister_world_streaming_task_domain();

} // namespace ideam::godot_ext
