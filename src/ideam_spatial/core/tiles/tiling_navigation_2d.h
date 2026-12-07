#pragma once

/**
 * @file tiling_navigation_2d.h
 * @brief Symmetry-accelerated A* pathfinding (fundamental cells & `Hexize` super-cells),
 *        multi-source Eikonal/Dijkstra wavefront flow-fields, and barycentric sub-triangle splats
 *        (`ideam_spatial/core/tiles/`).
 *
 * @note Thread-safety: All methods are pure read-only queries against `TilingRegion2D<T>` and
 *       safe for concurrent worker-thread invocation.
 */

#include "export.h"
#include "core/geometry/geometry_common.h"
#include "core/geometry/polygon_math_2d.h"
#include "core/tiles/tile_common.h"
#include "core/tiles/tiling_region_2d.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core {

/**
 * @brief Multi-goal navigation flow-field output across a `TilingRegion2D<T>`.
 */
template <FloatingPointScalar T = float>
struct TilingFlowFieldResult {
    using Vec2 = glm::vec<2, T>;

    std::vector<T> arrival_costs;       ///< Geodesic cost to reach nearest goal (infinity if unreachable)
    std::vector<int32_t> next_cell_ids; ///< Optimal next neighbor cell ID along shortest path to goal
    std::vector<uint16_t> wave_steps;   ///< Topological hop count from nearest goal
    std::vector<Vec2> flow_vectors;     ///< Normalized 2D world-space steering direction per cell
};

/**
 * @brief Analytical 6-subtriangle barycentric weight breakdown for a point inside a triangle/hex cell.
 */
template <FloatingPointScalar T = float>
struct BarycentricSubSplatPOD {
    glm::vec<3, T> barycentric_uvw{static_cast<T>(0)}; ///< Standard (u, v, w) vertex weights
    uint8_t active_sub_triangle = 0u;                  ///< 0..5 sub-triangle sector around centroid
    std::array<T, 6> sector_weights{};                 ///< Blended weights across the 6 sectors
};

/**
 * @brief Pure C++26 A* pathfinding, Dijkstra flow-field, and splat atlas routines for `TilingRegion2D<T>`.
 */
template <FloatingPointScalar T = float>
struct IDEAM_SPATIAL_API TilingNavigation2D {
    using Vec2   = glm::vec<2, T>;
    using Vec3   = glm::vec<3, T>;
    using Region = TilingRegion2D<T>;

    /** @brief Result bundle containing reachability, cell path, and world-space waypoints. */
    struct TilingPathSearchResult {
        bool reachable = false;
        std::vector<uint32_t> cell_path;
        std::vector<Vec2> world_points;
    };

    /** @brief Binary min-heap A* search across fundamental/stitched cells respecting edge ports. */
    [[nodiscard]] static std::vector<uint32_t> find_path_cells(
        const Region &p_region,
        uint32_t p_start_cell,
        uint32_t p_end_cell,
        std::span<const T> p_cell_cost_multipliers,
        bool p_manhattan_heuristic = false
    );

    /** @brief Convenience overload returning `TilingPathSearchResult` with world centroids. */
    [[nodiscard]] static TilingPathSearchResult find_path_cells(
        const Region &p_region,
        uint32_t p_start_cell,
        uint32_t p_end_cell,
        bool p_manhattan_heuristic = false
    ) {
        TilingPathSearchResult res;
        res.cell_path = find_path_cells(p_region, p_start_cell, p_end_cell, std::span<const T>{}, p_manhattan_heuristic);
        res.reachable = !res.cell_path.empty();
        res.world_points.reserve(res.cell_path.size());
        const auto cells = p_region.get_cells();
        for (uint32_t cid : res.cell_path) {
            if (cid < cells.size()) {
                res.world_points.emplace_back(static_cast<T>(cells[cid].center.x), static_cast<T>(cells[cid].center.y));
            }
        }
        return res;
    }

    /** @brief Binary min-heap A* search across aggregated `HexSuperCellPOD` macro-hexagons. */
    [[nodiscard]] static std::vector<uint32_t> find_path_hex_super_cells(
        const Region &p_region,
        uint32_t p_start_hex,
        uint32_t p_end_hex,
        bool p_manhattan_heuristic = false
    );

    /** @brief Multi-source Dijkstra/Eikonal wavefront flow-field across all cells in `p_region`. */
    [[nodiscard]] static TilingFlowFieldResult<T> compute_flow_field(
        const Region &p_region,
        std::span<const uint32_t> p_goal_cells,
        std::span<const T> p_cell_cost_multipliers = {}
    );

    /** @brief Evaluates 3-vertex barycentric coordinates and 6-sector centroidal splat weights. */
    [[nodiscard]] static BarycentricSubSplatPOD<T> evaluate_triangle_sub_splat(
        const Vec2 &p_v0,
        const Vec2 &p_v1,
        const Vec2 &p_v2,
        const Vec2 &p_point
    ) noexcept;

    /** @brief Generates the 1-to-6 sub-triangle RGB splat masks across canonical equilateral subdivisions. */
    static void generate_equilateral_hex_splat_atlas(
        uint32_t p_splat_size,
        std::vector<Vec3> &r_out_pixels,
        std::vector<uint32_t> &r_out_splat_count_offsets
    );
};

} // namespace ideam::core
