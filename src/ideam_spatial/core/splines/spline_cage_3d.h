#pragma once

/**
 * @file spline_cage_3d.h
 * @brief Pure C++26 multi-spline volumetric cage engine (`ideam::core::SplineCageVolume3D<T>`).
 *
 * Defines a sculptural 3D volume from meridian splines (`v = 0..1`) and closed latitude rib
 * splines, with automatic junction pinning, optional bilateral X-symmetry, Gordon-style
 * transfinite surface evaluation, and `SurfaceQuadMesh3D<T>` tessellation.
 *
 * @note Thread-safety: `sample_position`, `sample_frame`, and `tessellate_quad_mesh` are `const`
 *       and thread-safe once the cage splines are populated and pinned.
 */

#include "export.h"
#include "core/mesh/surface_common.h"
#include "core/splines/spline_3d.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <vector>

namespace ideam::core {

/**
 * @brief Identifies whether a cage curve is a longitudinal meridian or closed latitude rib.
 */
enum class CageSplineFamily : uint8_t {
    MERIDIAN = 0,
    LATITUDE = 1
};

/**
 * @brief Reference to a specific control point inside a `SplineCageVolume3D`.
 */
struct CageSplinePointRef {
    CageSplineFamily family = CageSplineFamily::MERIDIAN;
    uint32_t spline_index   = 0u;
    uint32_t point_index    = 0u;

    [[nodiscard]] constexpr bool operator==(const CageSplinePointRef &p_other) const noexcept {
        return family == p_other.family &&
               spline_index == p_other.spline_index &&
               point_index == p_other.point_index;
    }
};

/**
 * @brief Coincident control-point group pinned together at poles or meridian-rib intersections.
 */
struct CageJunctionPin {
    std::vector<CageSplinePointRef> members;
};

/**
 * @brief Multi-spline sculptural 3D volume supporting transfinite surface sampling and quad tessellation.
 */
template <FloatingPointScalar T = float>
class IDEAM_SPATIAL_API SplineCageVolume3D {
public:
    using Vec3  = glm::vec<3, T>;
    using Frame = SurfaceFrame3DPOD<T>;

private:
    std::vector<Spline3D<T>> meridians_;
    std::vector<Spline3D<T>> latitudes_;
    std::vector<T> latitude_v_params_;
    std::vector<CageJunctionPin> junction_pins_;
    bool bilateral_symmetry_ = true;

    [[nodiscard]] Vec3 _eval_meridian_loft(T p_u, T p_v) const;
    void _apply_pin_group(const CageSplinePointRef &p_ref, const Vec3 &p_pos);
    [[nodiscard]] bool _find_mirror_partner(
        const CageSplinePointRef &p_ref,
        const Vec3 &p_before_pos,
        CageSplinePointRef &r_partner
    ) const noexcept;

public:
    SplineCageVolume3D() = default;
    ~SplineCageVolume3D() = default;

    void clear();

    [[nodiscard]] bool is_valid() const noexcept { return meridians_.size() >= 2u; }

    void set_bilateral_symmetry(bool p_enable) noexcept { bilateral_symmetry_ = p_enable; }
    [[nodiscard]] bool get_bilateral_symmetry() const noexcept { return bilateral_symmetry_; }

    [[nodiscard]] const std::vector<Spline3D<T>> &meridians() const noexcept { return meridians_; }
    [[nodiscard]] std::vector<Spline3D<T>> &meridians_mut() noexcept { return meridians_; }

    [[nodiscard]] const std::vector<Spline3D<T>> &latitudes() const noexcept { return latitudes_; }
    [[nodiscard]] std::vector<Spline3D<T>> &latitudes_mut() noexcept { return latitudes_; }

    [[nodiscard]] const std::vector<T> &latitude_v_params() const noexcept { return latitude_v_params_; }
    [[nodiscard]] std::vector<T> &latitude_v_params_mut() noexcept { return latitude_v_params_; }

    [[nodiscard]] const std::vector<CageJunctionPin> &junction_pins() const noexcept { return junction_pins_; }

    uint32_t add_meridian(const Spline3D<T> &p_spline);
    uint32_t add_latitude(const Spline3D<T> &p_spline, T p_v_param);

    /**
     * @brief Groups control points within `p_tolerance` into shared `CageJunctionPin` records.
     */
    void rebuild_junction_pins(T p_tolerance = static_cast<T>(1e-3));

    /**
     * @brief Returns `true` if `p_ref` is the canonical owner of its pin group (or is unpinned).
     */
    [[nodiscard]] bool is_canonical_point(const CageSplinePointRef &p_ref) const noexcept;

    /**
     * @brief Moves `p_ref` to `p_new_pos`, updates all pinned mates atomically, and optionally
     *        mirrors the edit across `X = 0` to the symmetric partner.
     */
    void propagate_point_edit(
        const CageSplinePointRef &p_ref,
        const Vec3 &p_new_pos,
        bool p_apply_symmetry = true
    );

    // --- Parametric Surface Evaluation & Quad-Mesh Tessellation ---

    [[nodiscard]] Vec3 sample_position(T p_u, T p_v) const;

    [[nodiscard]] Frame sample_frame(
        T p_u,
        T p_v,
        uint32_t p_patch_id = 0u
    ) const;

    [[nodiscard]] SurfaceQuadMesh3D<T> tessellate_quad_mesh(
        uint32_t p_u_subdivs = 16u,
        uint32_t p_v_subdivs = 12u,
        uint32_t p_patch_id = 0u
    ) const;

    // --- Preset & Analytic-Surface Cage Builders ---

    void setup_ellipsoid_cage(
        const Vec3 &p_half_extents,
        T p_egg_taper = static_cast<T>(0),
        uint32_t p_meridians = 4u,
        uint32_t p_latitudes = 1u
    );

    void setup_from_surface_sampler(
        const std::function<Vec3(T p_u, T p_v)> &p_sampler,
        uint32_t p_meridians = 4u,
        uint32_t p_latitudes = 1u,
        uint32_t p_meridian_points = 5u
    );
};

} // namespace ideam::core
