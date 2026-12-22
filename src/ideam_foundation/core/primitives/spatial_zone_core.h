#pragma once

/**
 * @file spatial_zone_core.h
 * @brief Pure C++26 DOD PODs and geometric solvers for priority spatial reservation zones,
 *        multi-channel interference, quiet-zone falloff multipliers, sightline cone/ray
 *        checks, and aperture-framing alignment.
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/primitives`), zero `godot-cpp` includes.
 * @note Alignment & Layout: `SpatialZonePOD` is `alignas(64)` and exactly 64 bytes,
 *       trivially copyable for direct storage in contiguous DOD buffers.
 * @note Thread-safety: All free functions are stateless and reentrant.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <type_traits>

namespace ideam::core::primitives {

/**
 * @brief Analytic volume shape used by a `SpatialZonePOD`.
 */
enum class SpatialZoneShape : uint8_t {
    SPHERE = 0u, ///< Isotropic sphere centered at `center` with `radius`.
    BOX    = 1u, ///< Axis-aligned box centered at `center` with `half_extents`.
    CONE   = 2u  ///< Sightline/attention cone originating at `center` along unit `half_extents` (`radius` = length).
};

inline constexpr uint32_t kSpatialChannelNone      = 0u;
inline constexpr uint32_t kSpatialChannelAcoustic  = 1u << 0;
inline constexpr uint32_t kSpatialChannelVisual    = 1u << 1;
inline constexpr uint32_t kSpatialChannelTraffic   = 1u << 2;
inline constexpr uint32_t kSpatialChannelExclusion = 1u << 3;
inline constexpr uint32_t kSpatialChannelQuietZone = 1u << 4;
inline constexpr uint32_t kSpatialChannelAll       = 0x1Fu;

inline constexpr uint8_t kSpatialZoneFlagActive = 1u << 0;

/**
 * @brief Contiguous POD descriptor for a priority spatial reservation/interference zone (64 bytes).
 */
struct alignas(64) SpatialZonePOD {
    float    center[3]           = {0.0f, 0.0f, 0.0f}; ///< World-space center (or apex for `CONE`).
    float    radius              = 1.0f;               ///< Sphere radius or cone length.
    float    half_extents[3]     = {1.0f, 1.0f, 1.0f}; ///< Box half-extents or unit cone forward axis.
    float    falloff_radius      = 0.0f;               ///< Smooth outer falloff apron beyond core shape.
    float    cos_half_angle      = 0.70710678f;        ///< Cosine of cone half-angle (`CONE` shape).
    float    density_multiplier  = 1.0f;               ///< Quiet-zone density multiplier (`[0, 1]`).
    float    contrast_multiplier = 1.0f;               ///< Quiet-zone contrast multiplier (`[0, 1]`).
    uint32_t channel_mask        = kSpatialChannelExclusion; ///< Bitmask of `kSpatialChannel*`.
    uint32_t zone_id             = 0u;                 ///< Unique caller/resource zone identifier.
    int32_t  priority            = 0;                  ///< Reservation priority (higher overrides lower).
    uint8_t  shape               = static_cast<uint8_t>(SpatialZoneShape::SPHERE);
    uint8_t  flags               = kSpatialZoneFlagActive;
    uint8_t  reserved[6]         = {0};                ///< Explicit padding to 64 bytes.
};

static_assert(sizeof(SpatialZonePOD) == 64, "SpatialZonePOD must be exactly 64 bytes.");
static_assert(alignof(SpatialZonePOD) == 64, "SpatialZonePOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<SpatialZonePOD>, "SpatialZonePOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<SpatialZonePOD>, "SpatialZonePOD must be standard layout.");

namespace detail {

[[nodiscard]] constexpr float _smooth_falloff(float p_dist, float p_falloff) noexcept {
    if (p_dist <= 0.0f) {
        return 1.0f;
    }
    if (p_falloff <= 0.0f || p_dist >= p_falloff) {
        return 0.0f;
    }
    const float t = 1.0f - (p_dist / p_falloff);
    return t * t * (3.0f - 2.0f * t);
}

[[nodiscard]] inline bool _segment_intersects_sphere(
        const float p_o[3],
        const float p_d[3],
        float p_len_sq,
        const float p_c[3],
        float p_r) noexcept {
    if (p_r <= 0.0f) {
        return false;
    }
    const float ocx = p_o[0] - p_c[0];
    const float ocy = p_o[1] - p_c[1];
    const float ocz = p_o[2] - p_c[2];
    const float r_sq = p_r * p_r;
    if (p_len_sq <= 1e-8f) {
        return (ocx * ocx + ocy * ocy + ocz * ocz) <= r_sq;
    }
    const float t = std::clamp(-(ocx * p_d[0] + ocy * p_d[1] + ocz * p_d[2]) / p_len_sq, 0.0f, 1.0f);
    const float cx = ocx + t * p_d[0];
    const float cy = ocy + t * p_d[1];
    const float cz = ocz + t * p_d[2];
    return (cx * cx + cy * cy + cz * cz) <= r_sq;
}

[[nodiscard]] inline bool _segment_intersects_aabb(
        const float p_o[3],
        const float p_d[3],
        const float p_c[3],
        const float p_h[3]) noexcept {
    float tmin = 0.0f;
    float tmax = 1.0f;
    for (int i = 0; i < 3; ++i) {
        const float bmin = p_c[i] - std::max(0.0f, p_h[i]);
        const float bmax = p_c[i] + std::max(0.0f, p_h[i]);
        if (std::abs(p_d[i]) < 1e-8f) {
            if (p_o[i] < bmin || p_o[i] > bmax) {
                return false;
            }
        } else {
            const float inv = 1.0f / p_d[i];
            float t1 = (bmin - p_o[i]) * inv;
            float t2 = (bmax - p_o[i]) * inv;
            if (t1 > t2) {
                std::swap(t1, t2);
            }
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) {
                return false;
            }
        }
    }
    return true;
}

} // namespace detail

/**
 * @brief Evaluates smooth zone membership in `[0.0f, 1.0f]` at world point `(px, py, pz)`.
 * @param p_zone Zone descriptor POD.
 * @param px X coordinate.
 * @param py Y coordinate.
 * @param pz Z coordinate.
 * @return `1.0f` inside core volume, smoothly tapering to `0.0f` across `falloff_radius`.
 */
[[nodiscard]] inline float evaluate_zone_membership(
        const SpatialZonePOD &p_zone,
        float px,
        float py,
        float pz) noexcept {
    if ((p_zone.flags & kSpatialZoneFlagActive) == 0u) {
        return 0.0f;
    }

    const float dx = px - p_zone.center[0];
    const float dy = py - p_zone.center[1];
    const float dz = pz - p_zone.center[2];
    const float falloff = std::max(0.0f, p_zone.falloff_radius);

    switch (static_cast<SpatialZoneShape>(p_zone.shape)) {
        case SpatialZoneShape::SPHERE: {
            const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
            return detail::_smooth_falloff(dist - std::max(0.0f, p_zone.radius), falloff);
        }
        case SpatialZoneShape::BOX: {
            const float qx = std::max(0.0f, std::abs(dx) - std::max(0.0f, p_zone.half_extents[0]));
            const float qy = std::max(0.0f, std::abs(dy) - std::max(0.0f, p_zone.half_extents[1]));
            const float qz = std::max(0.0f, std::abs(dz) - std::max(0.0f, p_zone.half_extents[2]));
            const float dist = std::sqrt(qx * qx + qy * qy + qz * qz);
            return detail::_smooth_falloff(dist, falloff);
        }
        case SpatialZoneShape::CONE: {
            const float len = std::max(0.0f, p_zone.radius);
            float fx = p_zone.half_extents[0];
            float fy = p_zone.half_extents[1];
            float fz = p_zone.half_extents[2];
            const float flen = std::sqrt(fx * fx + fy * fy + fz * fz);
            if (flen <= 1e-6f || len <= 1e-6f) {
                return 0.0f;
            }
            fx /= flen;
            fy /= flen;
            fz /= flen;

            const float proj = dx * fx + dy * fy + dz * fz;
            if (proj < -falloff || proj > len + falloff) {
                return 0.0f;
            }
            const float d_sq = dx * dx + dy * dy + dz * dz;
            const float d = std::sqrt(d_sq);
            if (d <= 1e-6f) {
                return 1.0f;
            }
            const float cos_angle = proj / d;
            if (cos_angle < p_zone.cos_half_angle) {
                return 0.0f;
            }
            const float axial_excess = std::max(0.0f, proj - len);
            const float back_excess = std::max(0.0f, -proj);
            return detail::_smooth_falloff(std::max(axial_excess, back_excess), falloff);
        }
    }
    return 0.0f;
}

/**
 * @brief Returns `true` if any active zone matching `p_channel_mask` with `priority >= p_requester_priority`
 *        reserves point `(px, py, pz)`.
 */
[[nodiscard]] inline bool is_point_reserved_in_zones(
        std::span<const SpatialZonePOD> p_zones,
        float px,
        float py,
        float pz,
        uint32_t p_channel_mask,
        int32_t p_requester_priority = 0,
        uint32_t p_ignore_zone_id = 0u) noexcept {
    for (const SpatialZonePOD &z : p_zones) {
        if ((z.flags & kSpatialZoneFlagActive) == 0u) {
            continue;
        }
        if (p_ignore_zone_id != 0u && z.zone_id == p_ignore_zone_id) {
            continue;
        }
        if ((z.channel_mask & p_channel_mask) == 0u) {
            continue;
        }
        if (z.priority < p_requester_priority) {
            continue;
        }
        if (evaluate_zone_membership(z, px, py, pz) > 0.0f) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Sums interference weights across all active zones overlapping `(px, py, pz)` on `p_channel_mask`.
 */
[[nodiscard]] inline float compute_channel_interference(
        std::span<const SpatialZonePOD> p_zones,
        float px,
        float py,
        float pz,
        uint32_t p_channel_mask,
        uint32_t p_ignore_zone_id = 0u) noexcept {
    float total = 0.0f;
    for (const SpatialZonePOD &z : p_zones) {
        if ((z.flags & kSpatialZoneFlagActive) == 0u) {
            continue;
        }
        if (p_ignore_zone_id != 0u && z.zone_id == p_ignore_zone_id) {
            continue;
        }
        if ((z.channel_mask & p_channel_mask) == 0u) {
            continue;
        }
        total += evaluate_zone_membership(z, px, py, pz);
    }
    return total;
}

/**
 * @brief Computes quiet-zone density and contrast damping multipliers at `(px, py, pz)`.
 */
inline void evaluate_quiet_zone_multipliers(
        std::span<const SpatialZonePOD> p_zones,
        float px,
        float py,
        float pz,
        float &r_density_mult,
        float &r_contrast_mult) noexcept {
    r_density_mult = 1.0f;
    r_contrast_mult = 1.0f;
    for (const SpatialZonePOD &z : p_zones) {
        if ((z.flags & kSpatialZoneFlagActive) == 0u) {
            continue;
        }
        if ((z.channel_mask & kSpatialChannelQuietZone) == 0u) {
            continue;
        }
        const float w = evaluate_zone_membership(z, px, py, pz);
        if (w <= 0.0f) {
            continue;
        }
        const float d_target = std::clamp(z.density_multiplier, 0.0f, 1.0f);
        const float c_target = std::clamp(z.contrast_multiplier, 0.0f, 1.0f);
        const float d_blended = 1.0f + (d_target - 1.0f) * w;
        const float c_blended = 1.0f + (c_target - 1.0f) * w;
        r_density_mult = std::min(r_density_mult, d_blended);
        r_contrast_mult = std::min(r_contrast_mult, c_blended);
    }
}

/**
 * @brief Checks whether the straight segment from `p_origin` to `p_target` avoids blocking zones.
 */
[[nodiscard]] inline bool query_sightline_clear_in_zones(
        std::span<const SpatialZonePOD> p_zones,
        const float p_origin[3],
        const float p_target[3],
        uint32_t p_blocking_channels = kSpatialChannelVisual | kSpatialChannelExclusion,
        int32_t p_min_priority = 0,
        uint32_t p_ignore_zone_id = 0u) noexcept {
    const float d[3] = {
        p_target[0] - p_origin[0],
        p_target[1] - p_origin[1],
        p_target[2] - p_origin[2]
    };
    const float len_sq = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];

    for (const SpatialZonePOD &z : p_zones) {
        if ((z.flags & kSpatialZoneFlagActive) == 0u) {
            continue;
        }
        if (p_ignore_zone_id != 0u && z.zone_id == p_ignore_zone_id) {
            continue;
        }
        if ((z.channel_mask & p_blocking_channels) == 0u || z.priority < p_min_priority) {
            continue;
        }

        switch (static_cast<SpatialZoneShape>(z.shape)) {
            case SpatialZoneShape::SPHERE:
                if (detail::_segment_intersects_sphere(p_origin, d, len_sq, z.center, z.radius)) {
                    return false;
                }
                break;
            case SpatialZoneShape::BOX:
                if (detail::_segment_intersects_aabb(p_origin, d, z.center, z.half_extents)) {
                    return false;
                }
                break;
            case SpatialZoneShape::CONE:
                for (int s = 0; s <= 8; ++s) {
                    const float t = static_cast<float>(s) / 8.0f;
                    if (evaluate_zone_membership(z, p_origin[0] + d[0] * t, p_origin[1] + d[1] * t, p_origin[2] + d[2] * t) > 0.0f) {
                        return false;
                    }
                }
                break;
        }
    }
    return true;
}

/**
 * @brief Tests whether `p_focal_target` is framed through a circular aperture from `p_viewer`.
 * @param p_viewer Viewer world position.
 * @param p_aperture_center Center of the framing archway/window/door.
 * @param p_aperture_normal Aperture plane normal (non-zero).
 * @param p_aperture_radius Radius of the opening.
 * @param p_focal_target Target focal point beyond the aperture.
 * @param r_alignment_score Outputs alignment score in `[0.0f, 1.0f]` (`1.0` = dead center).
 * @return `true` if the ray intersects inside the aperture between viewer and target.
 */
[[nodiscard]] inline bool evaluate_aperture_framing_alignment(
        const float p_viewer[3],
        const float p_aperture_center[3],
        const float p_aperture_normal[3],
        float p_aperture_radius,
        const float p_focal_target[3],
        float &r_alignment_score) noexcept {
    r_alignment_score = 0.0f;
    if (p_aperture_radius <= 1e-5f) {
        return false;
    }

    const float nlen = std::sqrt(
            p_aperture_normal[0] * p_aperture_normal[0] +
            p_aperture_normal[1] * p_aperture_normal[1] +
            p_aperture_normal[2] * p_aperture_normal[2]);
    if (nlen <= 1e-6f) {
        return false;
    }
    const float nx = p_aperture_normal[0] / nlen;
    const float ny = p_aperture_normal[1] / nlen;
    const float nz = p_aperture_normal[2] / nlen;

    const float dx = p_focal_target[0] - p_viewer[0];
    const float dy = p_focal_target[1] - p_viewer[1];
    const float dz = p_focal_target[2] - p_viewer[2];
    const float denom = dx * nx + dy * ny + dz * nz;
    if (std::abs(denom) <= 1e-6f) {
        return false;
    }

    const float vx = p_aperture_center[0] - p_viewer[0];
    const float vy = p_aperture_center[1] - p_viewer[1];
    const float vz = p_aperture_center[2] - p_viewer[2];
    const float t = (vx * nx + vy * ny + vz * nz) / denom;
    if (t <= 0.0f || t >= 1.0f) {
        return false;
    }

    const float hx = p_viewer[0] + dx * t - p_aperture_center[0];
    const float hy = p_viewer[1] + dy * t - p_aperture_center[1];
    const float hz = p_viewer[2] + dz * t - p_aperture_center[2];
    const float radial_dist = std::sqrt(hx * hx + hy * hy + hz * hz);
    if (radial_dist > p_aperture_radius) {
        return false;
    }

    r_alignment_score = std::clamp(1.0f - (radial_dist / p_aperture_radius), 0.0f, 1.0f);
    return true;
}

} // namespace ideam::core::primitives
