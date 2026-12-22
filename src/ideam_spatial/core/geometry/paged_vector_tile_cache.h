#pragma once

/**
 * @file paged_vector_tile_cache.h
 * @brief Pure C++26 Paged Vector Tile Cache descriptors and PBR tile rasterizer
 *        (`ideam_spatial/core/geometry/`).
 *
 * Designed as the Sparse Virtual Texturing (SVT) stepping stone backed by
 * `MemoryManagerDOD`'s existing `PAGED` buffer API (`commit_page`, `evict_page`, `pin_page`,
 * `mark_page_dirty`), supporting live `PaletteBudgetResource` recoloring,
 * `IsohedralTiling2D` wallpaper domain folding, and `IdeamImages` Sobel normal derivation.
 *
 * @note Layer isolation: Pure C++26, ZERO `godot-cpp` includes.
 * @note Alignment & Layout: `VectorTileDescriptorPOD` is 64 bytes (`alignas(64)`).
 * @note Thread-safety: `rasterize_vector_tile_pbr()` is stateless and safe on disjoint outputs.
 */

#include "export.h"
#include "core/geometry/symmetry_2d.h"
#include "core/geometry/vector_ir.h"

#include <cstdint>
#include <type_traits>
#include <vector>

namespace ideam::core {

enum VectorTileFlags : uint32_t {
    TILE_FLAG_NONE                 = 0u,
    TILE_FLAG_DIRTY                = 1u << 0,
    TILE_FLAG_PINNED               = 1u << 1,
    TILE_FLAG_WALLPAPER_FOLD       = 1u << 2,
    TILE_FLAG_DERIVE_PBR           = 1u << 3,
    TILE_FLAG_VISIBILITY_REQUESTED = 1u << 4
};

/**
 * @brief 64-byte descriptor for one virtual tile page in the Paged Vector Tile Cache.
 */
struct alignas(64) VectorTileDescriptorPOD {
    uint32_t tile_id          = 0u;   // 4B
    uint32_t page_index       = 0u;   // 4B
    uint16_t atlas_slot_x     = 0u;   // 2B
    uint16_t atlas_slot_y     = 0u;   // 2B
    uint32_t vector_revision  = 0u;   // 4B -> 16B
    uint32_t palette_revision = 0u;   // 4B
    uint32_t flags            = 0u;   // 4B
    float    uv_min[2]        = {0.0f, 0.0f}; // 8B -> 32B
    float    uv_max[2]        = {1.0f, 1.0f}; // 8B
    float    bump_strength    = 2.0f; // 4B
    float    base_roughness   = 0.55f; // 4B -> 48B
    uint64_t last_used_frame  = 0ULL; // 8B
    uint32_t reserved[2]      = {0u, 0u}; // 8B -> Total = 64B
};

static_assert(sizeof(VectorTileDescriptorPOD) == 64, "VectorTileDescriptorPOD must be 64 bytes.");
static_assert(alignof(VectorTileDescriptorPOD) == 64, "VectorTileDescriptorPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<VectorTileDescriptorPOD>, "VectorTileDescriptorPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<VectorTileDescriptorPOD>, "VectorTileDescriptorPOD must be standard layout.");

/**
 * @brief Rasterizes a `VectorGraphicCore` tile over `[p_uv_min, p_uv_max]` into contiguous
 *        RGBA32F albedo and optional derived PBR height/normal/roughness channels.
 *
 * When `p_wallpaper_basis != nullptr`, query coordinates fold periodically into the
 * fundamental lattice cell before sampling. When `p_out_normal_rgba32f != nullptr`, tangent-space
 * normals are derived via `ideam::core::images::compute_normal_from_heightmap_rgba32f()`.
 */
IDEAM_SPATIAL_API void rasterize_vector_tile_pbr(
    const VectorGraphicCore &p_graphic,
    const VectorTileDescriptorPOD &p_desc,
    uint32_t p_tile_px,
    const LatticeBasis2DPOD<float> *p_wallpaper_basis,
    float *p_out_albedo_rgba32f,
    float *p_out_normal_rgba32f = nullptr,
    float *p_out_roughness_r32f = nullptr,
    float *p_scratch_height_r32f = nullptr
) noexcept;

} // namespace ideam::core
