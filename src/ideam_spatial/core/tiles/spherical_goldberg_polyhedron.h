#pragma once

/**
 * @file spherical_goldberg_polyhedron.h
 * @brief Spherical Goldberg Polyhedron `GP(f, 0)` (Hexagon / 12-Pentagon Geodesic Planet Grid)
 *        Generator & Topological Graph Builder (`ideam_spatial/core/tiles/`).
 *
 * Subdivides a canonical regular icosahedron by frequency `f >= 1` (`10*f^2 + 2` dual cells),
 * dualizes the geodesic triangulation into 12 regular pentagons and `10*(f^2 - 1)` hexagons,
 * and exports a `TilingRegion2D<T>` topological graph for seamless spherical pathfinding.
 *
 * @note Thread-safety: Read-only cell queries after `build_goldberg_sphere()` are thread-safe.
 */

#include "export.h"
#include "core/geometry/geometry_common.h"
#include "core/tiles/tiling_region_2d.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core {

/**
 * @brief Spherical pentagon or hexagon tile cell with orthonormal tangent frame and neighbor links.
 */
template <FloatingPointScalar T = float>
struct GoldbergCell3DPOD {
    using Vec3 = glm::vec<3, T>;

    uint32_t cell_id          = 0u;
    uint8_t valence           = 6u; ///< 5 for the 12 icosahedral pentagons, 6 for all hexagons
    uint8_t colour_id         = 0u; ///< 0, 1, or 2
    uint16_t generation_ring  = 0u; ///< Topological distance from North Pole pentagon (cell 0)
    bool is_pentagon          = false;
    T elevation               = static_cast<T>(0.0);

    Vec3 unit_normal{static_cast<T>(0.0), static_cast<T>(1.0), static_cast<T>(0.0)};
    Vec3 center_3d{static_cast<T>(0.0), static_cast<T>(1.0), static_cast<T>(0.0)};
    Vec3 tangent_u{static_cast<T>(1.0), static_cast<T>(0.0), static_cast<T>(0.0)};
    Vec3 tangent_v{static_cast<T>(0.0), static_cast<T>(0.0), static_cast<T>(1.0)};

    std::array<Vec3, 6> unit_vertices{};
    std::array<int32_t, 6> neighbor_cell_ids{{-1, -1, -1, -1, -1, -1}};
};

/**
 * @brief Spherical Goldberg Polyhedron `GP(f, 0)` generator and topology builder.
 */
template <FloatingPointScalar T = float>
class IDEAM_SPATIAL_API SphericalGoldbergPolyhedron {
public:
    using Vec2   = glm::vec<2, T>;
    using Vec3   = glm::vec<3, T>;
    using Cell3D = GoldbergCell3DPOD<T>;
    using Region = TilingRegion2D<T>;

private:
    uint32_t frequency_ = 3u; ///< Subdivision frequency f >= 1 -> 10*f^2 + 2 cells
    T radius_           = static_cast<T>(5.0);
    std::vector<Cell3D> cells_3d_;

public:
    SphericalGoldbergPolyhedron() = default;
    explicit SphericalGoldbergPolyhedron(uint32_t p_frequency, T p_radius = static_cast<T>(5.0)) noexcept;
    ~SphericalGoldbergPolyhedron() = default;

    void set_frequency(uint32_t p_frequency) noexcept {
        frequency_ = std::clamp(p_frequency, 1u, 24u);
    }
    [[nodiscard]] constexpr uint32_t get_frequency() const noexcept { return frequency_; }

    void set_radius(T p_radius) noexcept {
        radius_ = std::max(static_cast<T>(0.1), p_radius);
    }
    [[nodiscard]] constexpr T get_radius() const noexcept { return radius_; }

    void configure(uint32_t p_frequency, T p_radius) noexcept {
        set_frequency(p_frequency);
        set_radius(p_radius);
    }

    void build_spherical_region(Region &r_out_topology_region) {
        build_goldberg_sphere(r_out_topology_region);
    }

    [[nodiscard]] size_t get_cell_count() const noexcept { return cells_3d_.size(); }
    [[nodiscard]] size_t cell_count() const noexcept { return cells_3d_.size(); }
    [[nodiscard]] std::span<const Cell3D> get_cells_3d() const noexcept { return cells_3d_; }
    [[nodiscard]] std::span<const Cell3D> cells() const noexcept { return cells_3d_; }
    [[nodiscard]] std::span<Cell3D> get_cells_3d_mut() noexcept { return cells_3d_; }

    [[nodiscard]] std::vector<Vec3> cell_polygon_3d(uint32_t p_cell_id) const {
        std::vector<Vec3> out;
        if (p_cell_id < cells_3d_.size()) {
            const auto &c = cells_3d_[p_cell_id];
            out.reserve(c.valence);
            for (uint8_t k = 0u; k < c.valence; ++k) {
                out.push_back(c.unit_vertices[k] * radius_);
            }
        }
        return out;
    }

    [[nodiscard]] std::vector<int32_t> cell_neighbors(uint32_t p_cell_id) const {
        std::vector<int32_t> out;
        if (p_cell_id < cells_3d_.size()) {
            const auto &c = cells_3d_[p_cell_id];
            out.reserve(c.valence);
            for (uint8_t k = 0u; k < c.valence; ++k) {
                if (c.neighbor_cell_ids[k] >= 0) {
                    out.push_back(c.neighbor_cell_ids[k]);
                }
            }
        }
        return out;
    }

    [[nodiscard]] uint32_t locate_cell_from_direction(const Vec3 &p_direction) const noexcept {
        const int32_t cid = find_closest_cell(p_direction);
        return (cid < 0) ? INVALID_TILE_ID : static_cast<uint32_t>(cid);
    }

    /** @brief Builds `GP(frequency_, 0)` and populates `r_out_topology_region`. */
    void build_goldberg_sphere(Region &r_out_topology_region);

    /** @brief Finds the cell whose spherical cone contains `p_direction`. */
    [[nodiscard]] int32_t find_closest_cell(const Vec3 &p_direction) const noexcept;

    /** @brief Computes the great-circle geodesic distance between two cells. */
    [[nodiscard]] T spherical_distance_between_cells(uint32_t p_cell_a, uint32_t p_cell_b) const noexcept;
};

} // namespace ideam::core
