#pragma once

/**
 * @file world_streaming_render_common.h
 * @brief Pure C++26 PODs, constants, and frustum/transform helpers for `IdeamWorldStreaming`
 *        instancing, HLOD, and particle LOD channels (`src/ideam_worldgen/core/world_streaming/`).
 *
 * @note Compiled under `pure_core_env` with zero `godot_cpp` includes.
 * @note Uses single-precision floats (`float`) for transforms, AABBs, distances, and frustum
 *       planes in this version; a future double-precision simulation variant may introduce
 *       64-bit world coordinate PODs.
 */

#include "core/memory/memory_common.h"
#include "core/streaming/streaming_contract_types.h"

#include <cmath>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

inline constexpr uint32_t WS_MAX_INSTANCE_POOLS = 32u;
inline constexpr uint32_t WS_MAX_PARTICLE_POOLS = 32u;
inline constexpr uint32_t WS_MAX_RENDER_LODS    = 4u;

inline constexpr uint8_t WS_HLOD_STATE_INACTIVE     = 0u;
inline constexpr uint8_t WS_HLOD_STATE_ACTIVE_PROXY = 1u;
inline constexpr uint8_t WS_HLOD_STATE_SUBDIVIDED   = 2u;

inline constexpr uint8_t WS_INSTANCE_FLAG_NONE       = 0u;
inline constexpr uint8_t WS_INSTANCE_FLAG_ACTIVE     = 1u << 0;
inline constexpr uint8_t WS_INSTANCE_FLAG_HLOD_PROXY = 1u << 1;
inline constexpr uint8_t WS_INSTANCE_FLAG_DIRTY      = 1u << 2;
inline constexpr uint8_t WS_INSTANCE_FLAG_VISIBLE    = 1u << 3;

inline constexpr uint8_t WS_PARTICLE_FLAG_NONE      = 0u;
inline constexpr uint8_t WS_PARTICLE_FLAG_ACTIVE    = 1u << 0;
inline constexpr uint8_t WS_PARTICLE_FLAG_EMITTING  = 1u << 1;
inline constexpr uint8_t WS_PARTICLE_FLAG_PREWARMED = 1u << 2;
inline constexpr uint8_t WS_PARTICLE_FLAG_DIRTY     = 1u << 3;

inline constexpr uint32_t WS_FRUSTUM_FLAG_VALID = 1u << 0;

/** @brief Optional `ToolRegistry` hook ID allowing `IdeamVFX` (D3.4) to extend particle emitters. */
inline constexpr const char *STREAMING_VFX_PARTICLE_EXT_SERVICE_ID = "ideam.vfx.particle_streaming_ext";

/**
 * @brief Hierarchical LOD cluster proxy spanning a contiguous slice of child streaming cells.
 * @note Uses single-precision floats (`aabb_min`, `aabb_max`, `activation_distance`) in this version.
 */
struct alignas(64) HLODClusterPOD {
    uint64_t morton_key        = 0ULL;
    int32_t coord[3]           = {0, 0, 0};
    uint32_t parent_cluster_id = INVALID_ID;
    float aabb_min[3]          = {0.0f, 0.0f, 0.0f};
    float aabb_max[3]          = {0.0f, 0.0f, 0.0f};
    float activation_distance  = 128.0f;
    uint32_t child_cell_begin  = 0u;
    uint16_t child_cell_count  = 0u;
    uint16_t pool_id           = 0u;
    uint8_t level              = 0u;
    uint8_t state              = WS_HLOD_STATE_INACTIVE;
    uint8_t flags              = 0u;
    uint8_t reserved_pad       = 0u;
};

/**
 * @brief Streamed static/instanced mesh placement stored directly in Godot MultiMesh 3x4 row-major layout.
 * @note Uses single-precision floats (`xform[12]`, `bounding_radius`) in this version; a future
 *       double-precision simulation variant may introduce 64-bit world coordinate PODs.
 */
struct alignas(64) InstanceTransformPOD {
    float xform[12] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f
    };
    uint32_t cell_slot    = INVALID_ID;
    uint16_t pool_id      = 0u;
    uint8_t lod_mask      = 0x0Fu;
    uint8_t flags         = WS_INSTANCE_FLAG_NONE;
    float bounding_radius = 1.0f;
    uint32_t user_data    = 0u;
};

/**
 * @brief Per-pool MultiMesh batch offsets and per-LOD visible instance counts packed by `WS7`.
 */
struct alignas(64) InstancePoolPOD {
    uint32_t batch_float_offset[4] = {0u, 0u, 0u, 0u};
    uint32_t visible_count[4]      = {0u, 0u, 0u, 0u};
    uint32_t capacity              = 0u;
    uint16_t pool_id               = 0u;
    uint8_t lod_count              = 1u;
    uint8_t flags                  = 0u;
    float cull_margin              = 0.0f;
    float visibility_end           = 0.0f;
    uint32_t hlod_visible_count    = 0u;
    uint32_t hlod_float_offset     = 0u;
    uint32_t reserved[2]           = {0u, 0u};
};

/**
 * @brief Six Godot outward-facing camera frustum planes `(nx, ny, nz, d)` plus camera world position.
 * @note Uses single-precision floats in this version.
 */
struct alignas(16) StreamingFrustumPOD {
    float planes[6][4] = {
        {0.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f, 0.0f}
    };
    float camera_pos[3] = {0.0f, 0.0f, 0.0f};
    uint32_t flags      = 0u;
};

/**
 * @brief Streamed GPU particle emitter placement and runtime LOD/prewarm state evaluated by `WS8`.
 * @note Uses single-precision floats (`xform[12]`, `amount_ratio`, `prewarm_seconds`) in this version.
 */
struct alignas(64) ParticleEmitterPOD {
    float xform[12] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f
    };
    uint32_t cell_slot    = INVALID_ID;
    uint16_t pool_id      = 0u;
    uint8_t active_tier   = STREAMING_INVALID_TIER;
    uint8_t flags         = WS_PARTICLE_FLAG_NONE;
    float amount_ratio    = 1.0f;
    float prewarm_seconds = 0.0f;
};

/**
 * @brief Shared configuration & emitter budget snapshot for a `ParticleStreamPoolResource`.
 */
struct alignas(64) ParticlePoolPOD {
    float tier_amount_ratios[4]  = {1.0f, 0.6f, 0.3f, 0.1f};
    float tier_max_distances[4]  = {48.0f, 96.0f, 160.0f, 256.0f};
    float prewarm_time           = 0.0f;
    uint32_t max_active_emitters = 64u;
    uint32_t active_count        = 0u;
    uint16_t pool_id             = 0u;
    uint8_t lod_count            = 1u;
    uint8_t flags                = 0u;
    uint32_t reserved[4]         = {0u, 0u, 0u, 0u};
};

static_assert(std::is_trivially_copyable_v<HLODClusterPOD> && std::is_standard_layout_v<HLODClusterPOD>);
static_assert(sizeof(HLODClusterPOD) == 64, "HLODClusterPOD must be 64 bytes!");

static_assert(std::is_trivially_copyable_v<InstanceTransformPOD> && std::is_standard_layout_v<InstanceTransformPOD>);
static_assert(sizeof(InstanceTransformPOD) == 64, "InstanceTransformPOD must be 64 bytes!");

static_assert(std::is_trivially_copyable_v<InstancePoolPOD> && std::is_standard_layout_v<InstancePoolPOD>);
static_assert(sizeof(InstancePoolPOD) == 64, "InstancePoolPOD must be 64 bytes!");

static_assert(std::is_trivially_copyable_v<StreamingFrustumPOD> && std::is_standard_layout_v<StreamingFrustumPOD>);
static_assert(sizeof(StreamingFrustumPOD) == 112, "StreamingFrustumPOD must be 112 bytes!");

static_assert(std::is_trivially_copyable_v<ParticleEmitterPOD> && std::is_standard_layout_v<ParticleEmitterPOD>);
static_assert(sizeof(ParticleEmitterPOD) == 64, "ParticleEmitterPOD must be 64 bytes!");

static_assert(std::is_trivially_copyable_v<ParticlePoolPOD> && std::is_standard_layout_v<ParticlePoolPOD>);
static_assert(sizeof(ParticlePoolPOD) == 64, "ParticlePoolPOD must be 64 bytes!");

/** @brief Extracts translation `(x, y, z)` from a Godot 3x4 row-major `InstanceTransformPOD`. */
inline void ws_instance_origin(
    const InstanceTransformPOD& p_inst,
    float& r_x,
    float& r_y,
    float& r_z
) noexcept {
    r_x = p_inst.xform[3];
    r_y = p_inst.xform[7];
    r_z = p_inst.xform[11];
}

/** @brief Extracts translation `(x, y, z)` from a Godot 3x4 row-major `ParticleEmitterPOD`. */
inline void ws_particle_origin(
    const ParticleEmitterPOD& p_emitter,
    float& r_x,
    float& r_y,
    float& r_z
) noexcept {
    r_x = p_emitter.xform[3];
    r_y = p_emitter.xform[7];
    r_z = p_emitter.xform[11];
}

/**
 * @brief Tests whether a sphere lies at least partially inside `p_frustum` (Godot outward planes).
 * @return `true` if `WS_FRUSTUM_FLAG_VALID` is unset or the sphere is not strictly outside any plane.
 */
[[nodiscard]] inline bool ws_frustum_test_sphere(
    const StreamingFrustumPOD& p_frustum,
    float p_cx,
    float p_cy,
    float p_cz,
    float p_radius
) noexcept {
    if ((p_frustum.flags & WS_FRUSTUM_FLAG_VALID) == 0u) {
        return true;
    }
    const float r = (p_radius >= 0.0f) ? p_radius : 0.0f;
    for (int i = 0; i < 6; ++i) {
        const float* pl = p_frustum.planes[i];
        const float signed_dist = pl[0] * p_cx + pl[1] * p_cy + pl[2] * p_cz - pl[3];
        if (signed_dist > r) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Tests whether an axis-aligned box lies at least partially inside `p_frustum` (Godot outward planes).
 * @return `true` if `WS_FRUSTUM_FLAG_VALID` is unset or the AABB is not strictly outside any plane.
 */
[[nodiscard]] inline bool ws_frustum_test_aabb(
    const StreamingFrustumPOD& p_frustum,
    const float p_min[3],
    const float p_max[3]
) noexcept {
    if ((p_frustum.flags & WS_FRUSTUM_FLAG_VALID) == 0u) {
        return true;
    }
    for (int i = 0; i < 6; ++i) {
        const float* pl = p_frustum.planes[i];
        const float nx = (pl[0] >= 0.0f) ? p_min[0] : p_max[0];
        const float ny = (pl[1] >= 0.0f) ? p_min[1] : p_max[1];
        const float nz = (pl[2] >= 0.0f) ? p_min[2] : p_max[2];
        if ((pl[0] * nx + pl[1] * ny + pl[2] * nz - pl[3]) > 0.0f) {
            return false;
        }
    }
    return true;
}

} // namespace ideam::core
