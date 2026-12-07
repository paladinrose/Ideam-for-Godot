#pragma once

/**
 * @file tiling_region_2d.h
 * @brief Concrete 2D tiling region & topological mesh/graph container (`ideam_spatial/core/tiles/`).
 *
 * Provides:
 * - O(N) analytical lattice scanline fill with spatial-hashed vertex & undirected-edge deduplication.
 * - Closed `Spline2D<T>` boundary loop extraction (`find_borders()`), including islands and holes.
 * - Hexagonal super-cell aggregation (`hexize()`) producing 64-byte `HexSuperCellPOD` clusters.
 * - Linear-time cell removal (`remove_cells`), spatial containment, masking, and wave generation queries.
 *
 * @note Thread-safety: Read-only accessors (`get_cells`, `get_edges`, `contains_point`, etc.) are safe
 *       to call concurrently after construction/rebuild completes.
 */

#include "export.h"
#include "core/geometry/csg_2d.h"
#include "core/geometry/polygon_math_2d.h"
#include "core/splines/spline_2d.h"
#include "core/tiles/isohedral_tiling_2d.h"
#include "core/tiles/tile_common.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core {

/**
 * @brief Contiguous topological cell, vertex, edge, border, and hex super-cell region container.
 */
template <FloatingPointScalar T = float>
class IDEAM_SPATIAL_API TilingRegion2D {
public:
    using Vec2    = glm::vec<2, T>;
    using Spline2 = Spline2D<T>;
    using Tiling  = IsohedralTiling2D<T>;

private:
    Tiling tiling_{};
    int32_t priority_ = 0;

    // Flat contiguous cell, vertex & edge buffers
    std::vector<IsoCellPOD> cells_;
    std::vector<TileTransformPOD> cell_transforms_;
    std::vector<Vec2> shared_vertices_;
    std::vector<uint32_t> cell_vertex_indices_;

    std::vector<TileEdgePOD> edges_;
    std::vector<TileEdgeMetadataPOD> edge_metadata_;
    std::vector<uint32_t> cell_edge_indices_;
    std::vector<int32_t> cell_neighbor_indices_;

    std::vector<uint32_t> triangle_indices_;
    AABB2D<T> extents_{};

    // Border topology
    std::vector<uint32_t> border_cell_ids_;
    std::vector<uint32_t> border_edge_ids_;
    std::vector<uint32_t> border_vertex_ids_;
    std::vector<uint32_t> orphan_edge_ids_;
    std::vector<uint32_t> non_manifold_edge_ids_;
    std::vector<Spline2> border_outlines_;
    std::vector<PolylineSlicePOD> border_outline_slices_;

    // Dual-level hexagonal super-cell hierarchy
    std::vector<HexSuperCellPOD> hex_super_cells_;
    std::vector<uint32_t> hex_center_vertex_ids_;
    std::vector<uint32_t> hex_child_cell_indices_;
    std::vector<uint32_t> hex_edge_ids_;
    std::vector<TileEdgePOD> hex_edges_;

    // Synthesized seam bridge quads
    std::vector<BridgeQuadCellPOD> bridge_quads_;

    [[nodiscard]] static uint8_t _get_target_hex_valence(WallpaperGroupId p_group) noexcept;

public:
    TilingRegion2D() = default;
    explicit TilingRegion2D(const Tiling &p_tiling, int32_t p_priority = 0) noexcept
        : tiling_(p_tiling), priority_(p_priority) {}
    ~TilingRegion2D() = default;

    // ========================================================================
    // Configuration & Underlying Generator Access
    // ========================================================================

    void set_tiling(const Tiling &p_tiling) noexcept { tiling_ = p_tiling; }
    [[nodiscard]] constexpr const Tiling &get_tiling() const noexcept { return tiling_; }
    [[nodiscard]] constexpr Tiling &get_tiling_mut() noexcept { return tiling_; }

    void set_priority(int32_t p_priority) noexcept { priority_ = p_priority; }
    [[nodiscard]] constexpr int32_t get_priority() const noexcept { return priority_; }

    void clear() noexcept;
    [[nodiscard]] bool is_empty() const noexcept { return cells_.empty(); }

    // ========================================================================
    // Region Building, Vertex/Edge Deduplication, `find_borders` & `hexize`
    // ========================================================================

    /** @brief Fills an AABB, welds topology in O(N), extracts borders, and optionally runs `hexize()`. */
    void build_from_aabb(
        const AABB2D<T> &p_bounds,
        const Vec2 &p_seed_point = Vec2(static_cast<T>(0.0)),
        bool p_auto_hexize = true,
        int p_edge_subdivisions = 12
    );

    /** @brief Fills closed `Spline2D` contours, welds topology, extracts borders, and optionally hexizes. */
    void build_from_splines(
        std::span<const Spline2> p_region_splines,
        const Vec2 &p_seed_point = Vec2(static_cast<T>(0.0)),
        TilingCoverageMode p_coverage_mode = TilingCoverageMode::INCLUDE_STRADDLING,
        int p_spline_subdivisions = 12,
        bool p_auto_hexize = true
    );

    /** @brief Low-level O(N) topological builder welding world-space cell polygons and pairing twins. */
    void rebuild_topology_from_polygons(
        std::span<const std::vector<Vec2>> p_cell_polygons,
        std::span<const IsoCellPOD> p_cell_templates,
        std::span<const TileTransformPOD> p_transforms,
        T p_weld_tolerance = GeometryConstants<T>::WELD_EPSILON
    );

    /** @brief Marks `CELL_FLAG_ON_BORDER` on perimeter cells and extracts closed `Spline2D` outlines. */
    void find_borders();

    /** @brief Aggregates hexagonal-group fundamental cells into `HexSuperCellPOD` macro-hexagons. */
    void hexize();

    /** @brief Removes specified cell indices in linear time, remaps references, and refreshes borders. */
    void remove_cells(std::span<const uint32_t> p_cell_ids_to_remove);

    // ========================================================================
    // Contiguous Span Accessors
    // ========================================================================

    [[nodiscard]] size_t get_cell_count() const noexcept { return cells_.size(); }
    [[nodiscard]] size_t get_vertex_count() const noexcept { return shared_vertices_.size(); }
    [[nodiscard]] size_t get_edge_count() const noexcept { return edges_.size(); }
    [[nodiscard]] size_t get_hex_super_cell_count() const noexcept { return hex_super_cells_.size(); }

    [[nodiscard]] size_t cell_count() const noexcept { return cells_.size(); }
    [[nodiscard]] size_t edge_count() const noexcept { return edges_.size(); }
    [[nodiscard]] size_t hex_super_cell_count() const noexcept { return hex_super_cells_.size(); }
    [[nodiscard]] std::span<const IsoCellPOD> cells() const noexcept { return cells_; }
    [[nodiscard]] std::span<const HexSuperCellPOD> hex_super_cells() const noexcept { return hex_super_cells_; }
    [[nodiscard]] std::span<const Vec2> shared_vertices() const noexcept { return shared_vertices_; }
    [[nodiscard]] std::vector<Vec2> cell_polygon(uint32_t p_cell_id) const { return get_cell_polygon_points(p_cell_id); }
    [[nodiscard]] std::span<const int32_t> cell_neighbors(uint32_t p_cell_id) const noexcept { return get_cell_neighbors(p_cell_id); }

    [[nodiscard]] uint32_t contains_point(const Vec2 &p_point) const noexcept {
        int32_t cid = -1;
        return (contains_point(p_point, cid) && cid >= 0) ? static_cast<uint32_t>(cid) : INVALID_TILE_ID;
    }

    void populate_from_aabb(
        const Tiling &p_tiling,
        const Vec2 &p_min,
        const Vec2 &p_max,
        const Vec2 &p_seed,
        int32_t p_priority = 0,
        int p_edge_subdivisions = 12
    ) {
        set_tiling(p_tiling);
        set_priority(p_priority);
        build_from_aabb(AABB2D<T>{p_min, p_max}, p_seed, false, p_edge_subdivisions);
    }

    void populate_from_spline(
        const Tiling &p_tiling,
        const Spline2 &p_spline,
        const Vec2 &p_seed,
        int32_t p_priority = 0,
        TilingCoverageMode p_mode = TilingCoverageMode::INCLUDE_STRADDLING,
        int p_subdivs = 12
    ) {
        set_tiling(p_tiling);
        set_priority(p_priority);
        std::span<const Spline2> sp(&p_spline, 1);
        build_from_splines(sp, p_seed, p_mode, p_subdivs, false);
    }

    void build_hex_super_cells() { hexize(); }

    [[nodiscard]] std::span<const IsoCellPOD> get_cells() const noexcept { return cells_; }
    [[nodiscard]] std::span<IsoCellPOD> get_cells_mut() noexcept { return cells_; }

    [[nodiscard]] std::span<const TileTransformPOD> get_cell_transforms() const noexcept { return cell_transforms_; }
    [[nodiscard]] std::span<const Vec2> get_vertices() const noexcept { return shared_vertices_; }
    [[nodiscard]] std::span<const uint32_t> get_cell_vertex_indices() const noexcept { return cell_vertex_indices_; }

    [[nodiscard]] std::span<const TileEdgePOD> get_edges() const noexcept { return edges_; }
    [[nodiscard]] std::span<TileEdgePOD> get_edges_mut() noexcept { return edges_; }
    [[nodiscard]] std::span<const TileEdgeMetadataPOD> get_edge_metadata() const noexcept { return edge_metadata_; }
    [[nodiscard]] std::span<TileEdgeMetadataPOD> get_edge_metadata_mut() noexcept { return edge_metadata_; }

    [[nodiscard]] std::span<const uint32_t> get_cell_edge_indices() const noexcept { return cell_edge_indices_; }
    [[nodiscard]] std::span<const int32_t> get_cell_neighbor_indices() const noexcept { return cell_neighbor_indices_; }
    [[nodiscard]] std::span<int32_t> get_cell_neighbor_indices_mut() noexcept { return cell_neighbor_indices_; }

    [[nodiscard]] std::span<const uint32_t> get_triangle_indices() const noexcept { return triangle_indices_; }
    [[nodiscard]] constexpr const AABB2D<T> &get_extents() const noexcept { return extents_; }

    // Per-Cell Slice Helpers
    [[nodiscard]] std::span<const uint32_t> get_cell_vertices(uint32_t p_cell_id) const noexcept;
    [[nodiscard]] std::span<const uint32_t> get_cell_edges(uint32_t p_cell_id) const noexcept;
    [[nodiscard]] std::span<const int32_t> get_cell_neighbors(uint32_t p_cell_id) const noexcept;
    [[nodiscard]] std::vector<Vec2> get_cell_polygon_points(uint32_t p_cell_id) const;
    [[nodiscard]] AABB2D<T> get_cell_bounds(uint32_t p_cell_id) const noexcept;

    // Border & Outline Accessors
    [[nodiscard]] std::span<const uint32_t> get_border_cell_ids() const noexcept { return border_cell_ids_; }
    [[nodiscard]] std::span<const uint32_t> get_border_edge_ids() const noexcept { return border_edge_ids_; }
    [[nodiscard]] std::span<const uint32_t> get_border_vertex_ids() const noexcept { return border_vertex_ids_; }
    [[nodiscard]] std::span<const Spline2> get_border_outlines() const noexcept { return border_outlines_; }
    [[nodiscard]] std::span<const PolylineSlicePOD> get_border_outline_slices() const noexcept { return border_outline_slices_; }

    // Hex Super-Cell Accessors
    [[nodiscard]] std::span<const HexSuperCellPOD> get_hex_super_cells() const noexcept { return hex_super_cells_; }
    [[nodiscard]] std::span<const uint32_t> get_hex_center_vertex_ids() const noexcept { return hex_center_vertex_ids_; }
    [[nodiscard]] std::span<const uint32_t> get_hex_child_cell_indices() const noexcept { return hex_child_cell_indices_; }
    [[nodiscard]] std::span<const uint32_t> get_hex_edge_ids() const noexcept { return hex_edge_ids_; }
    [[nodiscard]] std::span<const TileEdgePOD> get_hex_edges() const noexcept { return hex_edges_; }
    [[nodiscard]] std::vector<Vec2> get_hexagon_center_points() const;

    // Bridge Quad Accessors
    [[nodiscard]] std::span<const BridgeQuadCellPOD> get_bridge_quads() const noexcept { return bridge_quads_; }
    void set_bridge_quads(std::vector<BridgeQuadCellPOD> p_quads) noexcept { bridge_quads_ = std::move(p_quads); }

    // ========================================================================
    // Spatial Containment, Masking & Generation Queries
    // ========================================================================

    /** @brief Checks if `p_point` lies inside any active cell, writing its index to `r_cell_id`. */
    [[nodiscard]] bool contains_point(const Vec2 &p_point, int32_t &r_cell_id) const noexcept;

    /** @brief Checks if `p_point` lies inside any `HexSuperCellPOD`. */
    [[nodiscard]] bool hex_contains_point(
        const Vec2 &p_point,
        int32_t &r_hex_id,
        int32_t *r_sub_cell_id = nullptr
    ) const noexcept;

    /** @brief Returns all cell indices overlapped by `p_mask`. */
    [[nodiscard]] std::vector<uint32_t> get_masked_cells(
        std::span<const Spline2> p_mask,
        bool p_thorough_check = true,
        int p_subdivisions = 12
    ) const;

    /** @brief Returns all cell indices strictly outside `p_mask`. */
    [[nodiscard]] std::vector<uint32_t> get_unmasked_cells(
        std::span<const Spline2> p_mask,
        bool p_thorough_check = true,
        int p_subdivisions = 12
    ) const;

    /** @brief Identifies which masked cells physically intersect a contour in `p_mask`. */
    void get_mask_intersected_cells(
        std::span<const Spline2> p_mask,
        std::span<const uint32_t> p_masked_cell_ids,
        std::vector<uint32_t> &r_intersected_cell_ids,
        std::vector<uint32_t> &r_mask_spline_ids,
        int p_subdivisions = 12
    ) const;

    /** @brief Returns cell indices sorted in ascending order of topological `generation`. */
    [[nodiscard]] std::vector<uint32_t> get_cell_ids_by_generation() const;

    void offset_region(const Vec2 &p_offset) noexcept;
    void scale_region(const Vec2 &p_scale) noexcept;
};

} // namespace ideam::core
