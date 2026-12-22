#pragma once

/**
 * @file render_tier_contract.h
 * @brief Pure C++26 Tier 0 multi-representation LOD contract shared across sibling packs
 *        via `MemoryBufferSelectionPOD::lod_levels[]` and `group_masks[]`.
 *
 * Allows Tier 2 sibling packs (`ideam_worldgen`, `ideam_presentation`, `ideam_runtime_sim`)
 * and Tier 1 (`ideam_spatial`) to coordinate impostors, meshes, paged vector tiles, live SDFs,
 * budgeted physics collider rebakes, and hero light priority with ZERO cross-pack `#include`s.
 *
 * @note Layer isolation: Pure C++26 (`ideam_foundation/core/primitives`), ZERO `godot-cpp` includes.
 * @note Alignment & Layout: `RenderTierEntityInputPOD` is 32 bytes (`alignas(32)`), trivially copyable.
 * @note Thread-safety: All helper functions are stateless and safe for parallel `WorkerThreadPool` lanes.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

/**
 * @brief Multi-representation LOD tiers written into `MemoryBufferSelectionPOD::lod_levels[]`.
 */
enum class RenderTier : uint8_t {
    TIER_0_IMPOSTOR_HLOD        = 0u, ///< Far distance: octahedral impostor / HLOD cluster proxy.
    TIER_1_LOW_POLY             = 1u, ///< Mid distance: simplified polygonal mesh.
    TIER_2_HIGH_POLY_VECTOR_TILE = 2u, ///< Near distance: high-poly mesh + paged 2D vector tile cache.
    TIER_3_LIVE_SDF_RAYMARCH    = 3u  ///< Hero / close-up / actively carved: live SDF raymarch.
};

/**
 * @brief Bitmask flags written into `MemoryBufferSelectionPOD::group_masks[]`.
 */
namespace render_tier_flags {
inline constexpr uint32_t NONE                 = 0u;
inline constexpr uint32_t DIRTY_SDF_DELTA      = 1u << 0; ///< Instance has uncompacted CSG delta ops.
inline constexpr uint32_t DIRTY_VECTOR_SURFACE = 1u << 1; ///< Instance needs paged vector tile re-rasterization.
inline constexpr uint32_t NEEDS_PHYSICS_REBAKE = 1u << 2; ///< Queued for rate-limited physics collider rebake.
inline constexpr uint32_t HERO_LIGHT_PRIORITY  = 1u << 3; ///< Boosted light importance & shadow eligibility.
inline constexpr uint32_t FORCE_LIVE_SDF       = 1u << 4; ///< Pins entity to `TIER_3_LIVE_SDF_RAYMARCH`.
inline constexpr uint32_t HAS_ACTIVE_DAMAGE    = 1u << 5; ///< Active destruction/carve promotes to live SDF within range.
inline constexpr uint32_t MANAGED_MASK         = 0x3Fu;
} // namespace render_tier_flags

/**
 * @brief 32-byte per-entity classification input for `RenderTierClassifierMetadataLogic`.
 */
struct alignas(32) RenderTierEntityInputPOD {
    float    position[3]      = {0.0f, 0.0f, 0.0f}; ///< World-space center position.
    float    bounding_radius  = 1.0f;                 ///< Approximate bounding sphere radius (meters).
    uint32_t state_flags      = 0u;                   ///< Input bitmask from `render_tier_flags`.
    uint8_t  prev_tier        = static_cast<uint8_t>(RenderTier::TIER_1_LOW_POLY);
    uint8_t  reserved[3]      = {0u, 0u, 0u};
    float    importance_bias  = 1.0f;                 ///< Scalar multiplier on projected VR screen size.
    float    max_sdf_distance = 12.0f;                ///< Max distance for damage-driven live SDF promotion.
};

static_assert(sizeof(RenderTierEntityInputPOD) == 32, "RenderTierEntityInputPOD must be exactly 32 bytes.");
static_assert(alignof(RenderTierEntityInputPOD) == 32, "RenderTierEntityInputPOD must be 32-byte aligned.");
static_assert(std::is_trivially_copyable_v<RenderTierEntityInputPOD>, "RenderTierEntityInputPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<RenderTierEntityInputPOD>, "RenderTierEntityInputPOD must be standard layout.");

/**
 * @brief Output produced by `classify_render_tier_vr()`.
 */
struct RenderTierClassificationResult {
    RenderTier tier       = RenderTier::TIER_1_LOW_POLY;
    uint32_t   group_mask = 0u;
    float      min_dist   = 0.0f;
    float      screen_px  = 0.0f;
};

/**
 * @brief VR stereo screen-size + hysteresis render-tier classifier.
 *
 * Uses `min(dist(pos, eye_left), dist(pos, eye_right))` so stereo eyes never select different
 * representation tiers or pop asymmetrically.
 */
[[nodiscard]] inline RenderTierClassificationResult classify_render_tier_vr(
    const RenderTierEntityInputPOD &p_entity,
    const float p_eye_left[3],
    const float p_eye_right[3],
    float p_focal_scale,
    float p_tier0_max_px,
    float p_tier1_max_px,
    float p_tier2_max_px,
    float p_hysteresis_ratio,
    float p_global_max_sdf_dist
) noexcept {
    const float dlx = p_entity.position[0] - p_eye_left[0];
    const float dly = p_entity.position[1] - p_eye_left[1];
    const float dlz = p_entity.position[2] - p_eye_left[2];
    const float drx = p_entity.position[0] - p_eye_right[0];
    const float dry = p_entity.position[1] - p_eye_right[1];
    const float drz = p_entity.position[2] - p_eye_right[2];

    const float dist_l_sq = dlx * dlx + dly * dly + dlz * dlz;
    const float dist_r_sq = drx * drx + dry * dry + drz * drz;
    const float min_dist  = std::sqrt(std::min(dist_l_sq, dist_r_sq));

    const float radius = std::max(0.01f, p_entity.bounding_radius);
    const float bias   = std::max(0.1f, p_entity.importance_bias);
    const float focal  = std::max(1.0f, p_focal_scale);
    const float screen_px = (2.0f * radius * focal * bias) / std::max(0.05f, min_dist);

    const float hyst = std::clamp(p_hysteresis_ratio, 0.0f, 0.45f);
    const float t0 = std::max(1.0f, p_tier0_max_px);
    const float t1 = std::max(t0 + 1.0f, p_tier1_max_px);
    const float t2 = std::max(t1 + 1.0f, p_tier2_max_px);

    const uint8_t prev = std::min<uint8_t>(p_entity.prev_tier, 3u);
    const float up0   = (prev >= 1u) ? (t0 * (1.0f - hyst)) : (t0 * (1.0f + hyst));
    const float up1   = (prev >= 2u) ? (t1 * (1.0f - hyst)) : (t1 * (1.0f + hyst));
    const float up2   = (prev >= 3u) ? (t2 * (1.0f - hyst)) : (t2 * (1.0f + hyst));

    RenderTier tier = RenderTier::TIER_0_IMPOSTOR_HLOD;
    if (screen_px >= up2) {
        tier = RenderTier::TIER_3_LIVE_SDF_RAYMARCH;
    } else if (screen_px >= up1) {
        tier = RenderTier::TIER_2_HIGH_POLY_VECTOR_TILE;
    } else if (screen_px >= up0) {
        tier = RenderTier::TIER_1_LOW_POLY;
    }

    uint32_t mask = p_entity.state_flags & render_tier_flags::MANAGED_MASK;
    const float sdf_dist_cap = (p_entity.max_sdf_distance > 0.0f)
        ? std::min(p_entity.max_sdf_distance, p_global_max_sdf_dist)
        : p_global_max_sdf_dist;

    const bool wants_sdf =
        (mask & render_tier_flags::FORCE_LIVE_SDF) != 0u ||
        (((mask & (render_tier_flags::DIRTY_SDF_DELTA | render_tier_flags::HAS_ACTIVE_DAMAGE)) != 0u) &&
         min_dist <= sdf_dist_cap);

    if (wants_sdf) {
        tier = RenderTier::TIER_3_LIVE_SDF_RAYMARCH;
    }
    if ((mask & render_tier_flags::DIRTY_SDF_DELTA) != 0u) {
        mask |= render_tier_flags::NEEDS_PHYSICS_REBAKE;
    }

    return {tier, mask, min_dist, screen_px};
}

} // namespace ideam::core
