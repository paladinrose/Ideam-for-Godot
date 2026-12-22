#pragma once

/**
 * @file octahedral_impostor_core.h
 * @brief Pure C++26 Cigolle octahedral impostor mapping, MultiMesh custom-data packing, and
 *        SDF orthographic atlas baking (`ideam_spatial/core/mesh/`).
 *
 * @note Layer isolation: Pure C++26, ZERO `godot-cpp` includes.
 * @note Alignment & Layout: `ImpostorAtlasConfigPOD` (32B, `alignas(16)`), `ImpostorCustomDataPOD` (16B, `alignas(16)`).
 * @note Thread-safety: All mapping/packing/baking functions are stateless and reentrant.
 */

#include "export.h"
#include "core/geometry/sdf_ir.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace ideam::core {

/**
 * @brief 32-byte octahedral impostor atlas bake configuration.
 */
struct alignas(16) ImpostorAtlasConfigPOD {
    uint32_t grid_dim        = 8u;     ///< Number of cells along each atlas axis (e.g., 8 -> 8x8 views).
    uint32_t tile_size_px    = 32u;    ///< Pixel width/height of each view cell.
    uint8_t  hemisphere_only = 1u;     ///< Non-zero uses upper-hemisphere octahedral mapping (`y >= 0`).
    uint8_t  reserved[3]     = {0u, 0u, 0u};
    float    bounding_radius = 1.0f;   ///< Half-extent of orthographic projection box.
    float    aabb_center[3]  = {0.0f, 0.0f, 0.0f};
    float    aabb_extent     = 1.0f;   ///< Max orthographic raymarch depth half-span.
};

static_assert(sizeof(ImpostorAtlasConfigPOD) == 32, "ImpostorAtlasConfigPOD must be 32 bytes.");
static_assert(alignof(ImpostorAtlasConfigPOD) == 16, "ImpostorAtlasConfigPOD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<ImpostorAtlasConfigPOD>, "ImpostorAtlasConfigPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<ImpostorAtlasConfigPOD>, "ImpostorAtlasConfigPOD must be standard layout.");

/**
 * @brief 16-byte MultiMesh `INSTANCE_CUSTOM` payload storing selected octahedral cell UV.
 */
struct alignas(16) ImpostorCustomDataPOD {
    float cell_u        = 0.0f; ///< Atlas cell U origin `[0, 1)`.
    float cell_v        = 0.0f; ///< Atlas cell V origin `[0, 1)`.
    float cell_scale    = 0.125f; ///< Cell width/height in normalized atlas UV (`1 / grid_dim`).
    float yaw_and_blend = 0.0f; ///< Fractional cell elevation/yaw blend hint.
};

static_assert(sizeof(ImpostorCustomDataPOD) == 16, "ImpostorCustomDataPOD must be 16 bytes.");
static_assert(alignof(ImpostorCustomDataPOD) == 16, "ImpostorCustomDataPOD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<ImpostorCustomDataPOD>, "ImpostorCustomDataPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<ImpostorCustomDataPOD>, "ImpostorCustomDataPOD must be standard layout.");

/** @brief Full-sphere octahedral encode (`unit vec3` -> `[0, 1]^2`). */
[[nodiscard]] inline glm::vec2 oct_encode_full(const glm::vec3 &p_dir) noexcept {
    const float l = glm::length(p_dir);
    glm::vec3 n = (l > 1.0e-6f) ? (p_dir / l) : glm::vec3(0.0f, 1.0f, 0.0f);
    const float inv_l1 = 1.0f / std::max(1.0e-6f, std::abs(n.x) + std::abs(n.y) + std::abs(n.z));
    n *= inv_l1;
    if (n.y < 0.0f) {
        const float ox = (1.0f - std::abs(n.z)) * (n.x >= 0.0f ? 1.0f : -1.0f);
        const float oz = (1.0f - std::abs(n.x)) * (n.z >= 0.0f ? 1.0f : -1.0f);
        n.x = ox;
        n.z = oz;
    }
    return glm::vec2(n.x * 0.5f + 0.5f, n.z * 0.5f + 0.5f);
}

/** @brief Full-sphere octahedral decode (`[0, 1]^2` -> `unit vec3`). */
[[nodiscard]] inline glm::vec3 oct_decode_full(const glm::vec2 &p_uv) noexcept {
    const glm::vec2 f = p_uv * 2.0f - glm::vec2(1.0f);
    glm::vec3 n(f.x, 1.0f - std::abs(f.x) - std::abs(f.y), f.y);
    if (n.y < 0.0f) {
        const float ox = (1.0f - std::abs(n.z)) * (n.x >= 0.0f ? 1.0f : -1.0f);
        const float oz = (1.0f - std::abs(n.x)) * (n.z >= 0.0f ? 1.0f : -1.0f);
        n.x = ox;
        n.z = oz;
    }
    const float len = glm::length(n);
    return (len > 1.0e-6f) ? (n / len) : glm::vec3(0.0f, 1.0f, 0.0f);
}

/** @brief Upper-hemisphere (`y >= 0`) octahedral encode (`unit vec3` -> `[0, 1]^2`). */
[[nodiscard]] inline glm::vec2 oct_encode_hemi(const glm::vec3 &p_dir) noexcept {
    const float l = glm::length(p_dir);
    glm::vec3 n = (l > 1.0e-6f) ? (p_dir / l) : glm::vec3(0.0f, 1.0f, 0.0f);
    n.y = std::max(0.0f, n.y);
    const float inv_l1 = 1.0f / std::max(1.0e-6f, std::abs(n.x) + n.y + std::abs(n.z));
    n.x *= inv_l1;
    n.z *= inv_l1;
    const float u = 0.5f * (n.x + n.z) + 0.5f;
    const float v = 0.5f * (n.x - n.z) + 0.5f;
    return glm::clamp(glm::vec2(u, v), glm::vec2(0.0f), glm::vec2(1.0f));
}

/** @brief Upper-hemisphere octahedral decode (`[0, 1]^2` -> `unit vec3` with `y >= 0`). */
[[nodiscard]] inline glm::vec3 oct_decode_hemi(const glm::vec2 &p_uv) noexcept {
    const glm::vec2 f = p_uv * 2.0f - glm::vec2(1.0f);
    const float nx = 0.5f * (f.x + f.y);
    const float nz = 0.5f * (f.x - f.y);
    const float ny = std::max(0.0f, 1.0f - std::abs(nx) - std::abs(nz));
    const glm::vec3 v(nx, ny, nz);
    const float len = glm::length(v);
    return (len > 1.0e-6f) ? (v / len) : glm::vec3(0.0f, 1.0f, 0.0f);
}

/** @brief Packs octahedral cell coordinates into a 16B `ImpostorCustomDataPOD` for `INSTANCE_CUSTOM`. */
[[nodiscard]] inline ImpostorCustomDataPOD pack_impostor_custom_data_for_dir(
    const glm::vec3 &p_view_dir,
    uint32_t p_grid_dim,
    bool p_hemisphere_only
) noexcept {
    const uint32_t g = std::max(1u, p_grid_dim);
    const glm::vec2 uv = p_hemisphere_only ? oct_encode_hemi(p_view_dir) : oct_encode_full(p_view_dir);
    const float scale = 1.0f / static_cast<float>(g);
    const float gx = std::clamp(uv.x * static_cast<float>(g - 1u), 0.0f, static_cast<float>(g - 1u));
    const float gy = std::clamp(uv.y * static_cast<float>(g - 1u), 0.0f, static_cast<float>(g - 1u));
    const uint32_t ix = static_cast<uint32_t>(std::floor(gx + 0.5f));
    const uint32_t iy = static_cast<uint32_t>(std::floor(gy + 0.5f));

    ImpostorCustomDataPOD out;
    out.cell_u        = static_cast<float>(ix) * scale;
    out.cell_v        = static_cast<float>(iy) * scale;
    out.cell_scale    = scale;
    out.yaw_and_blend = std::clamp(p_view_dir.y, -1.0f, 1.0f);
    return out;
}

/**
 * @brief Bakes an `SDFBytecodeStream` into orthographic octahedral albedo + normal/depth `RGBA32F` atlases.
 */
IDEAM_SPATIAL_API void bake_sdf_impostor_atlas(
    const SDFBytecodeStream &p_sdf,
    const ImpostorAtlasConfigPOD &p_cfg,
    std::vector<float> &r_albedo_rgba32f,
    std::vector<float> &r_normal_depth_rgba32f
);

} // namespace ideam::core
