#pragma once

/**
 * @file hyperbolic_tiling_2d.h
 * @brief Non-Euclidean Hyperbolic `{p, q}` Poincaré Disk Tiling Generator & `SU(1, 1)` Möbius
 *        Isometry Engine (`ideam_spatial/core/tiles/`).
 *
 * Implements hyperbolic `{p, q}` tessellations satisfying `(p - 2) * (q - 2) > 4` inside the unit
 * Poincaré disk (`|z| < 1`), exact `SU(1, 1)` Möbius isometries (`MobiusSU11POD<T>`), orthogonal
 * circular-arc geodesics (`PoincareGeodesicArcPOD<T>`), and topological `TilingRegion2D<T>` export.
 *
 * @note Thread-safety: Static math helpers are pure and stateless; read-only access after
 *       `build_poincare_region()` is thread-safe.
 */

#include "export.h"
#include "core/geometry/geometry_common.h"
#include "core/tiles/tiling_region_2d.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

namespace ideam::core {

/**
 * @brief `PSU(1, 1)` complex Möbius transformation acting on unit Poincaré disk coordinates `z = x + i*y`.
 */
template <FloatingPointScalar T = float>
struct alignas(16) MobiusSU11POD {
    using Vec2 = glm::vec<2, T>;

    Vec2 a{static_cast<T>(1.0), static_cast<T>(0.0)}; ///< Complex real/imag
    Vec2 b{static_cast<T>(0.0), static_cast<T>(0.0)}; ///< Complex real/imag
    bool reflect_conjugate = false;                    ///< Conjugates input z before applying Möbius map
};

static_assert(std::is_trivially_copyable_v<MobiusSU11POD<float>>);

/**
 * @brief Euclidean representation of the unique hyperbolic geodesic arc connecting `start` and `end`.
 */
template <FloatingPointScalar T = float>
struct PoincareGeodesicArcPOD {
    using Vec2 = glm::vec<2, T>;

    Vec2 start{static_cast<T>(0.0)};
    Vec2 end{static_cast<T>(0.0)};
    Vec2 circle_center{static_cast<T>(0.0)};
    T circle_radius  = static_cast<T>(0.0);
    T start_angle    = static_cast<T>(0.0);
    T delta_angle    = static_cast<T>(0.0);
    bool is_diameter = true;
};

static_assert(std::is_trivially_copyable_v<PoincareGeodesicArcPOD<float>>);

/**
 * @brief Non-Euclidean hyperbolic `{p, q}` Poincaré disk tiling generator.
 */
template <FloatingPointScalar T = float>
class IDEAM_SPATIAL_API HyperbolicTiling2D {
public:
    using Vec2   = glm::vec<2, T>;
    using Region = TilingRegion2D<T>;

private:
    uint32_t schlafli_p_       = 7u; ///< Polygon vertex/edge count p
    uint32_t schlafli_q_       = 3u; ///< Vertex valence q
    uint32_t generation_rings_ = 2u; ///< Breadth-first reflection rings (0..5)
    uint32_t arc_subdivisions_ = 8u; ///< Subdivisions per hyperbolic geodesic edge
    Vec2 mobius_focus_{static_cast<T>(0.0), static_cast<T>(0.0)};

    std::vector<std::vector<Vec2>> raw_cell_disk_vertices_;

public:
    HyperbolicTiling2D() = default;
    HyperbolicTiling2D(uint32_t p_p, uint32_t p_q, uint32_t p_rings = 2u) noexcept;
    ~HyperbolicTiling2D() = default;

    // ========================================================================
    // Hyperbolic {p, q} Geometry & SU(1, 1) Möbius Math Primitives
    // ========================================================================

    /** @brief Returns true iff `{p, q}` forms a valid hyperbolic tessellation: `(p - 2) * (q - 2) > 4`. */
    [[nodiscard]] static constexpr bool is_hyperbolic_schlafli(int p_p, int p_q) noexcept {
        if (p_p < 3 || p_q < 3) return false;
        return (p_p - 2) * (p_q - 2) > 4;
    }

    /** @brief Unsigned variant of `is_hyperbolic_schlafli`. */
    [[nodiscard]] static constexpr bool is_valid_hyperbolic_pq(uint32_t p_p, uint32_t p_q) noexcept {
        if (p_p < 3u || p_q < 3u) return false;
        return (p_p - 2u) * (p_q - 2u) > 4u;
    }

    /** @brief Computes Euclidean vertex radius `r_0 in (0, 1)` of the fundamental central `{p, q}` polygon. */
    [[nodiscard]] static T compute_fundamental_vertex_radius(uint32_t p_p, uint32_t p_q) noexcept;

    [[nodiscard]] static T compute_central_vertex_radius(uint32_t p_p, uint32_t p_q) noexcept {
        return compute_fundamental_vertex_radius(p_p, p_q);
    }

    /** @brief Builds an `SU(1, 1)` hyperbolic translation mapping origin `(0, 0)` to `p_target`. */
    [[nodiscard]] static MobiusSU11POD<T> make_hyperbolic_translation(const Vec2 &p_target) noexcept;

    /** @brief Builds an `SU(1, 1)` rotation around the origin by `p_angle_rad`. */
    [[nodiscard]] static MobiusSU11POD<T> make_hyperbolic_rotation(T p_angle_rad) noexcept;

    /** @brief Applies `p_mobius` to a point `p_z` inside the unit Poincaré disk. */
    [[nodiscard]] static Vec2 apply_mobius(const MobiusSU11POD<T> &p_mobius, const Vec2 &p_z) noexcept;

    /** @brief Reflects `p_z` across the hyperbolic geodesic passing through `p_a` and `p_b`. */
    [[nodiscard]] static Vec2 reflect_across_geodesic(
        const Vec2 &p_z,
        const Vec2 &p_a,
        const Vec2 &p_b
    ) noexcept;

    /** @brief Computes the orthogonal Euclidean circular arc connecting `p_a` and `p_b`. */
    [[nodiscard]] static PoincareGeodesicArcPOD<T> compute_geodesic_arc(
        const Vec2 &p_a,
        const Vec2 &p_b
    ) noexcept;

    /** @brief Samples `p_subdivisions + 1` points along the hyperbolic geodesic from `p_a` to `p_b`. */
    [[nodiscard]] static std::vector<Vec2> sample_geodesic_segment(
        const Vec2 &p_a,
        const Vec2 &p_b,
        uint32_t p_subdivisions = 8u
    );

    [[nodiscard]] static std::vector<Vec2> sample_geodesic_arc(
        const Vec2 &p_a,
        const Vec2 &p_b,
        uint32_t p_subdivisions = 8u
    ) {
        return sample_geodesic_segment(p_a, p_b, p_subdivisions);
    }

    /** @brief Hyperbolic metric distance `d_H(z1, z2)` inside the unit disk. */
    [[nodiscard]] static T hyperbolic_distance(const Vec2 &p_z1, const Vec2 &p_z2) noexcept;

    // ========================================================================
    // Configuration & TilingRegion2D Generation
    // ========================================================================

    void configure(
        uint32_t p_p,
        uint32_t p_q,
        uint32_t p_rings,
        uint32_t p_subdivs,
        const Vec2 &p_focus
    ) noexcept {
        set_schlafli_pq(p_p, p_q);
        set_generation_rings(p_rings);
        set_arc_subdivisions(p_subdivs);
        set_mobius_focus(p_focus);
    }

    void set_schlafli_pq(uint32_t p_p, uint32_t p_q) noexcept;
    [[nodiscard]] constexpr uint32_t get_schlafli_p() const noexcept { return schlafli_p_; }
    [[nodiscard]] constexpr uint32_t get_schlafli_q() const noexcept { return schlafli_q_; }

    void set_generation_rings(uint32_t p_rings) noexcept {
        generation_rings_ = std::min(p_rings, 5u);
    }
    [[nodiscard]] constexpr uint32_t get_generation_rings() const noexcept { return generation_rings_; }

    void set_arc_subdivisions(uint32_t p_subdivs) noexcept {
        arc_subdivisions_ = std::clamp(p_subdivs, 1u, 32u);
    }
    [[nodiscard]] constexpr uint32_t get_arc_subdivisions() const noexcept { return arc_subdivisions_; }

    void set_mobius_focus(const Vec2 &p_focus) noexcept;
    [[nodiscard]] constexpr Vec2 get_mobius_focus() const noexcept { return mobius_focus_; }

    [[nodiscard]] std::span<const std::vector<Vec2>> get_raw_cell_disk_vertices() const noexcept {
        return raw_cell_disk_vertices_;
    }

    /** @brief Generates the `{p, q}` tessellation and populates `r_out_region`. */
    void build_poincare_region(Region &r_out_region);
};

} // namespace ideam::core
