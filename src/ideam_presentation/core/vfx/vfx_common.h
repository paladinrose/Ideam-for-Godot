#pragma once

/**
 * @file vfx_common.h
 * @brief Pure C++26 DOD PODs, enums, and inline particle/field/trail/PDE math helpers
 *        for `IdeamVFX` (`ideam_presentation`).
 *
 * Strictly pure C++26 with zero `godot_cpp` includes so `pure_core_env` compiles cleanly.
 *
 * @note Alignment & Layout: All hot PODs are `alignas(64)` with exact 64B or 128B sizes
 *       verified via `static_assert(std::is_trivially_copyable_v<...>)` and `sizeof` checks.
 * @note Thread-safety: Inline value helpers are stateless and thread-safe.
 */

#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

/**
 * @brief Volumetric emitter spawn shape evaluated by `ParticleEmitterClaimTransformLogic` and `VfxDOD`.
 */
enum class ParticleEmitterShape : uint8_t {
    SPHERE_VOLUME    = 0,
    BOX_EXTENTS      = 1,
    DIRECTIONAL_CONE = 2
};

/**
 * @brief Time-integration accuracy order for 3D velocity-field particle advection.
 */
enum class AdvectionIntegratorOrder : uint8_t {
    EXPLICIT_EULER = 0,
    MIDPOINT_RK2   = 1,
    CLASSICAL_RK4  = 2
};

/**
 * @brief Cross-section orientation strategy for `VfxTrailRibbon3D` and ribbon generation.
 */
enum class VfxTrailAlignmentMode : uint8_t {
    CAMERA_BILLBOARD = 0,
    VELOCITY_UP      = 1,
    WORLD_UP         = 2
};

/**
 * @brief 3D volumetric force/velocity field synthesis mode for `VfxFieldVolume3D`.
 */
enum class VfxFieldKind : uint8_t {
    CURL_NOISE       = 0,
    VORTEX_SWIRL     = 1,
    RADIAL_ATTRACTOR = 2,
    DIRECTIONAL_WIND = 3
};

/**
 * @brief Manifold surface PDE mode for `IdeamVFX` surface solvers.
 */
enum class VfxPdeSurfaceKind : uint8_t {
    WAVE_EQUATION = 0,
    HEAT_ABLATION = 1
};

namespace vfx_emitter_flags {
inline constexpr uint32_t ENABLED         = 1u << 0;
inline constexpr uint32_t EMITTING        = 1u << 1;
inline constexpr uint32_t WORLD_SPACE     = 1u << 2;
inline constexpr uint32_t USE_CURL_FIELD  = 1u << 3;
inline constexpr uint32_t GENERATE_TRAILS = 1u << 4;
inline constexpr uint32_t GPU_SUB_EMIT    = 1u << 5;
inline constexpr uint32_t STREAMED_CELL   = 1u << 6;
} // namespace vfx_emitter_flags

namespace vfx_field_flags {
inline constexpr uint32_t ENABLED         = 1u << 0;
inline constexpr uint32_t PROCEDURAL_CURL = 1u << 1;
inline constexpr uint32_t DIVERGENCE_FREE = 1u << 2;
inline constexpr uint32_t DENSITY_SPLAT   = 1u << 3;
} // namespace vfx_field_flags

/**
 * @brief Contiguous DOD particle emitter parameters (128 bytes, `alignas(64)`).
 */
struct alignas(64) VfxEmitterConfigPOD {
    // Cache line 0 (0..64)
    float origin[3]             = {0.0f, 0.0f, 0.0f}; // 12B
    float velocity_spread       = 1.0f;               // 4B  -> 16B
    float extents[3]            = {0.5f, 0.5f, 0.5f}; // 12B
    float base_lifetime         = 2.0f;               // 4B  -> 32B
    float initial_velocity[3]   = {0.0f, 4.0f, 0.0f}; // 12B
    float lifetime_randomness   = 0.25f;              // 4B  -> 48B
    float gravity[3]            = {0.0f, -9.8f, 0.0f};// 12B
    float drag                  = 0.05f;              // 4B  -> 64B

    // Cache line 1 (64..128)
    float color_birth[4]        = {1.0f, 0.9f, 0.5f, 1.0f};  // 16B -> 80B
    float color_death[4]        = {0.8f, 0.2f, 0.05f, 0.0f}; // 16B -> 96B
    float scale_birth           = 0.25f;              // 4B
    float scale_peak            = 1.0f;               // 4B
    float scale_death           = 0.0f;               // 4B
    float peak_time             = 0.25f;              // 4B  -> 112B
    float spawn_rate            = 32.0f;              // 4B
    uint16_t burst_count        = 16u;                // 2B
    uint8_t shape               = static_cast<uint8_t>(ParticleEmitterShape::SPHERE_VOLUME); // 1B
    uint8_t integrator_order    = static_cast<uint8_t>(AdvectionIntegratorOrder::MIDPOINT_RK2); // 1B -> 120B
    uint32_t seed_lo            = 1337u;              // 4B
    uint32_t flags              = vfx_emitter_flags::ENABLED | vfx_emitter_flags::EMITTING | vfx_emitter_flags::WORLD_SPACE; // 4B -> 128B
};

static_assert(sizeof(VfxEmitterConfigPOD) == 128, "VfxEmitterConfigPOD must be 128 bytes.");
static_assert(alignof(VfxEmitterConfigPOD) == 64, "VfxEmitterConfigPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<VfxEmitterConfigPOD>, "VfxEmitterConfigPOD must be trivially copyable.");

/**
 * @brief 3D voxel field grid descriptor for curl noise, vortex swirl, and P2G density splatting (64 bytes, `alignas(64)`).
 */
struct alignas(64) VfxFieldGridDescPOD {
    float origin[3]          = {-8.0f, -8.0f, -8.0f}; // 12B
    float cell_size          = 1.0f;                  // 4B  -> 16B
    float voxel_size[3]      = {1.0f, 1.0f, 1.0f};    // 12B
    float noise_frequency    = 0.15f;                 // 4B  -> 32B
    float curl_amplitude     = 4.0f;                  // 4B
    float time_offset        = 0.0f;                  // 4B
    float advection_strength = 1.0f;                  // 4B
    float grid_decay         = 0.0f;                  // 4B  -> 48B
    uint16_t grid_x          = 16u;                   // 2B
    uint16_t grid_y          = 16u;                   // 2B
    uint16_t grid_z          = 16u;                   // 2B
    uint8_t field_kind       = static_cast<uint8_t>(VfxFieldKind::CURL_NOISE); // 1B
    uint8_t flags            = static_cast<uint8_t>(vfx_field_flags::ENABLED | vfx_field_flags::PROCEDURAL_CURL); // 1B -> 56B
    uint32_t reserved[2]     = {0u, 0u};              // 8B  -> 64B
};

static_assert(sizeof(VfxFieldGridDescPOD) == 64, "VfxFieldGridDescPOD must be 64 bytes.");
static_assert(alignof(VfxFieldGridDescPOD) == 64, "VfxFieldGridDescPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<VfxFieldGridDescPOD>, "VfxFieldGridDescPOD must be trivially copyable.");

/**
 * @brief Ribbon trail geometry generation descriptor (64 bytes, `alignas(64)`).
 */
struct alignas(64) VfxRibbonConfigPOD {
    float camera_origin[3]     = {0.0f, 5.0f, 10.0f}; // 12B
    float head_half_width      = 0.15f;               // 4B  -> 16B
    float camera_forward[3]    = {0.0f, 0.0f, -1.0f}; // 12B
    float tail_half_width      = 0.01f;               // 4B  -> 32B
    int32_t num_trails         = 1;                   // 4B
    int32_t history_steps      = 24;                  // 4B
    float uv_tile_v            = 1.0f;                // 4B
    float min_segment_length   = 0.02f;               // 4B  -> 48B
    uint8_t alignment_mode     = static_cast<uint8_t>(VfxTrailAlignmentMode::CAMERA_BILLBOARD); // 1B
    uint8_t back_to_front      = 1u;                  // 1B
    uint8_t reserved[14]       = {0u};                // 14B -> 64B
};

static_assert(sizeof(VfxRibbonConfigPOD) == 64, "VfxRibbonConfigPOD must be 64 bytes.");
static_assert(alignof(VfxRibbonConfigPOD) == 64, "VfxRibbonConfigPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<VfxRibbonConfigPOD>, "VfxRibbonConfigPOD must be trivially copyable.");

/**
 * @brief Per-cell residency state stored by `VfxParticleStreamingHandler` against D1.5a2 (64 bytes, `alignas(64)`).
 */
struct alignas(64) VfxStreamCellRecordPOD {
    uint64_t cell_id          = 0ULL; // 8B
    float bounds_radius       = 8.0f; // 4B
    uint32_t active_tier      = 0u;   // 4B  -> 16B
    float origin[3]           = {0.0f, 0.0f, 0.0f}; // 12B
    uint32_t emitter_count    = 0u;   // 4B  -> 32B
    float amount_ratio        = 1.0f; // 4B
    float prewarm_seconds     = 0.0f; // 4B
    uint32_t flags            = 0u;   // 4B
    uint32_t pool_id          = 0u;   // 4B  -> 48B
    uint32_t vfx_profile_hash = 0u;   // 4B
    uint32_t reserved[3]      = {0u, 0u, 0u}; // 12B -> 64B
};

static_assert(sizeof(VfxStreamCellRecordPOD) == 64, "VfxStreamCellRecordPOD must be 64 bytes.");
static_assert(alignof(VfxStreamCellRecordPOD) == 64, "VfxStreamCellRecordPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<VfxStreamCellRecordPOD>, "VfxStreamCellRecordPOD must be trivially copyable.");

/**
 * @brief Aggregated runtime telemetry reported by `VfxDOD` and `DataOrientedVFX` (64 bytes, `alignas(64)`).
 */
struct alignas(64) VfxBatchTelemetryPOD {
    uint32_t registered_emitters     = 0u;
    uint32_t active_particles        = 0u;
    uint32_t spawned_this_frame      = 0u;
    uint32_t expired_this_frame      = 0u;
    uint32_t registered_fields       = 0u;
    uint32_t active_field_voxels     = 0u;
    uint32_t registered_ribbons      = 0u;
    uint32_t emitted_ribbon_vertices = 0u;
    uint32_t registered_pde_surfaces = 0u;
    uint32_t streamed_vfx_cells      = 0u;
    uint32_t gpu_sub_emissions       = 0u;
    uint32_t frame_counter           = 0u;
    uint32_t reserved[4]             = {0u, 0u, 0u, 0u};
};

static_assert(sizeof(VfxBatchTelemetryPOD) == 64, "VfxBatchTelemetryPOD must be 64 bytes.");
static_assert(alignof(VfxBatchTelemetryPOD) == 64, "VfxBatchTelemetryPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<VfxBatchTelemetryPOD>, "VfxBatchTelemetryPOD must be trivially copyable.");

namespace vfx {

/** @brief Smoothstep scale ramp over normalized age `t in [0, 1]`. */
[[nodiscard]] inline float eval_particle_scale_ramp(
    float p_t,
    float p_birth,
    float p_peak,
    float p_death,
    float p_peak_t
) noexcept {
    const float t = std::clamp(p_t, 0.0f, 1.0f);
    const float pt = std::clamp(p_peak_t, 0.01f, 0.99f);
    if (t <= pt) {
        const float u = t / pt;
        const float s = u * u * (3.0f - 2.0f * u);
        return p_birth + (p_peak - p_birth) * s;
    }
    const float u = (t - pt) / (1.0f - pt);
    const float s = u * u * (3.0f - 2.0f * u);
    return p_peak + (p_death - p_peak) * s;
}

/** @brief Evaluates analytic 3D trigonometric vector potential for divergence-free curl fields. */
inline void eval_procedural_curl_potential(
    float p_x,
    float p_y,
    float p_z,
    float p_freq,
    float p_time,
    float r_psi[3]
) noexcept {
    const float fx = p_x * p_freq + p_time;
    const float fy = p_y * p_freq + p_time * 0.73f;
    const float fz = p_z * p_freq - p_time * 0.51f;
    r_psi[0] = std::sin(fy) * std::cos(fz);
    r_psi[1] = std::sin(fz) * std::cos(fx);
    r_psi[2] = std::sin(fx) * std::cos(fy);
}

/** @brief Trilinearly samples a contiguous 3D `xyz3` vector field grid at world coordinate `p_world_pos`. */
inline void sample_vec3_grid_trilinear(
    const float *p_field_xyz3,
    const VfxFieldGridDescPOD &p_desc,
    const float p_world_pos[3],
    float r_out_xyz[3]
) noexcept {
    if (!p_field_xyz3 || p_desc.grid_x < 2u || p_desc.grid_y < 2u || p_desc.grid_z < 2u) {
        r_out_xyz[0] = r_out_xyz[1] = r_out_xyz[2] = 0.0f;
        return;
    }
    const int32_t nx = static_cast<int32_t>(p_desc.grid_x);
    const int32_t ny = static_cast<int32_t>(p_desc.grid_y);
    const int32_t nz = static_cast<int32_t>(p_desc.grid_z);

    const float gx = std::clamp((p_world_pos[0] - p_desc.origin[0]) / std::max(1e-5f, p_desc.voxel_size[0]), 0.0f, static_cast<float>(nx - 1));
    const float gy = std::clamp((p_world_pos[1] - p_desc.origin[1]) / std::max(1e-5f, p_desc.voxel_size[1]), 0.0f, static_cast<float>(ny - 1));
    const float gz = std::clamp((p_world_pos[2] - p_desc.origin[2]) / std::max(1e-5f, p_desc.voxel_size[2]), 0.0f, static_cast<float>(nz - 1));

    const int32_t x0 = std::min<int32_t>(nx - 2, static_cast<int32_t>(std::floor(gx)));
    const int32_t y0 = std::min<int32_t>(ny - 2, static_cast<int32_t>(std::floor(gy)));
    const int32_t z0 = std::min<int32_t>(nz - 2, static_cast<int32_t>(std::floor(gz)));
    const int32_t x1 = x0 + 1, y1 = y0 + 1, z1 = z0 + 1;

    const float tx = gx - static_cast<float>(x0);
    const float ty = gy - static_cast<float>(y0);
    const float tz = gz - static_cast<float>(z0);

    auto at = [&](int32_t ix, int32_t iy, int32_t iz, int c) noexcept -> float {
        const size_t idx = (static_cast<size_t>(iz) * static_cast<size_t>(ny) + static_cast<size_t>(iy)) * static_cast<size_t>(nx) + static_cast<size_t>(ix);
        return p_field_xyz3[idx * 3u + static_cast<size_t>(c)];
    };

    for (int c = 0; c < 3; ++c) {
        const float c00 = at(x0, y0, z0, c) + (at(x1, y0, z0, c) - at(x0, y0, z0, c)) * tx;
        const float c10 = at(x0, y1, z0, c) + (at(x1, y1, z0, c) - at(x0, y1, z0, c)) * tx;
        const float c01 = at(x0, y0, z1, c) + (at(x1, y0, z1, c) - at(x0, y0, z1, c)) * tx;
        const float c11 = at(x0, y1, z1, c) + (at(x1, y1, z1, c) - at(x0, y1, z1, c)) * tx;
        const float c0  = c00 + (c10 - c00) * ty;
        const float c1  = c01 + (c11 - c01) * ty;
        r_out_xyz[c] = (c0 + (c1 - c0) * tz) * p_desc.advection_strength;
    }
}

} // namespace vfx
} // namespace ideam::core
