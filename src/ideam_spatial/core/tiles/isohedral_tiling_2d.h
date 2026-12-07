#pragma once

/**
 * @file isohedral_tiling_2d.h
 * @brief Unified C++26 Wallpaper Group (17 IUCr groups) & Isohedral Tiling (81 Tactile IH01..IH93 types)
 *        mathematical engine (`ideam_spatial/core/tiles/`).
 *
 * Bridges:
 * - `tactile/tiling.hpp` (`csk::IsohedralTiling` & `csk::FillAlgorithm`) for the 81 isohedral tile
 *   topologies, 0..6 vertex parameters, 1..12 aspect matrices, J/U/S/I edge rules, and 3-coloring.
 * - `SymmetryMath2D<T>` for the 17 Wallpaper Groups (`P1`..`P6M`), explicit symmetry element handles,
 *   and fundamental domain presets.
 * - `Spline2D<T>` & `CSGMath2D<T>` for Escher-style curved tile edges and multi-modal region filling.
 *
 * @note Thread-safety: Read-only queries (`get_cell_world_matrix`, `get_cell_transform_pod`,
 *       `get_colour`, `step_to_neighbor`, `locate_cell_at_world_point`, `fill_region_aabb`,
 *       `fill_spline_region`) are safe on worker threads once mutating configuration has settled
 *       (and outline cache has been primed).
 */

#include "export.h"
#include "core/geometry/csg_2d.h"
#include "core/geometry/polygon_math_2d.h"
#include "core/geometry/symmetry_2d.h"
#include "core/splines/spline_2d.h"
#include "core/tiles/tile_common.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core {

/**
 * @brief Result of enumerating and classifying tiles across a 2D AABB or closed `Spline2D` region.
 */
template <FloatingPointScalar T = float>
struct TilingRegionFillResult {
    using Vec2 = glm::vec<2, T>;

    std::vector<IsoCellPOD> cells;
    std::vector<TileTransformPOD> transforms;
    std::vector<ClipClassification2D> classifications;

    std::vector<uint32_t> interior_cell_indices;
    std::vector<uint32_t> boundary_seam_cell_indices;
    std::vector<std::vector<Vec2>> clipped_boundary_polygons;
};

/**
 * @brief Pure C++26 crystallographic & isohedral prototile generator and region filler.
 */
template <FloatingPointScalar T = float>
class IDEAM_SPATIAL_API IsohedralTiling2D {
public:
    using Vec2       = glm::vec<2, T>;
    using Vec2i      = glm::vec<2, int32_t>;
    using Mat2       = glm::mat<2, 2, T>;
    using Mat3       = glm::mat<3, 3, T>;
    using Spline2    = Spline2D<T>;
    using BakedPOD   = BakedPrototilePOD<T>;
    using HandlesPOD = SymmetryElementHandlesPOD<T>;

private:
    TilingAuthoringMode authoring_mode_        = TilingAuthoringMode::WALLPAPER_GROUP_17;
    WallpaperGroupId wallpaper_group_          = WallpaperGroupId::P1;
    uint8_t tactile_ih_type_                   = 1u;
    FundamentalShapePreset shape_preset_       = FundamentalShapePreset::TACTILE_DEFAULT;

    Vec2 lattice_scale_{static_cast<T>(1.0), static_cast<T>(1.0)};
    T lattice_rotation_rad_                    = static_cast<T>(0.0);
    Vec2 lattice_origin_{static_cast<T>(0.0), static_cast<T>(0.0)};

    HandlesPOD symmetry_handles_{};
    BakedPOD baked_{};

    std::array<Spline2, BakedPOD::MAX_VERTICES> edge_splines_{};
    std::array<bool, BakedPOD::MAX_VERTICES> has_edge_spline_{false, false, false, false, false, false};

    mutable std::vector<Vec2> cached_deformed_outline_;
    mutable std::vector<uint32_t> cached_deformed_triangles_;
    mutable int cached_outline_subdivisions_   = -1;
    mutable bool outline_dirty_                = true;

    void _rebuild_from_tactile(const double *p_override_params = nullptr) noexcept;
    void _rebuild_default_symmetry_handles() noexcept;
    void _decompose_aspect_transforms() noexcept;
    void _compute_quotient_adjacency() noexcept;
    void _ensure_deformed_outline(int p_subdivisions_per_edge) const;

public:
    IsohedralTiling2D() noexcept;
    explicit IsohedralTiling2D(
        WallpaperGroupId p_group,
        FundamentalShapePreset p_preset = FundamentalShapePreset::TACTILE_DEFAULT
    ) noexcept;
    explicit IsohedralTiling2D(uint8_t p_tactile_ih_type) noexcept;
    ~IsohedralTiling2D() = default;

    // ========================================================================
    // Static Catalogue & Wallpaper <-> Tactile IH Lookup Helpers
    // ========================================================================

    /** @brief Returns true if `p_ih_type` (1..93) is one of the 81 valid Tactile Isohedral IDs. */
    [[nodiscard]] static bool is_valid_ih_type(uint8_t p_ih_type) noexcept;

    /** @brief Returns the span of all 81 valid Isohedral Tiling IDs (`csk::tiling_types`). */
    [[nodiscard]] static std::span<const uint8_t> get_all_ih_types() noexcept;

    /** @brief Returns all Isohedral Tiling IDs belonging to `p_group`. */
    [[nodiscard]] static std::vector<uint8_t> get_ih_types_for_wallpaper_group(WallpaperGroupId p_group);

    /** @brief Maps any valid Tactile Isohedral Tiling ID (`1..93`) to its owning `WallpaperGroupId`. */
    [[nodiscard]] static WallpaperGroupId map_ih_type_to_wallpaper_group(uint8_t p_ih_type) noexcept;

    /** @brief Returns the default fundamental shape preset for `p_group`. */
    [[nodiscard]] static constexpr FundamentalShapePreset get_default_legacy_shape_preset(
        WallpaperGroupId p_group
    ) noexcept;

    /** @brief Generates canonical primitive vertices for `p_preset` scaled by `p_scale`. */
    [[nodiscard]] static std::vector<Vec2> get_legacy_primitive_vertices(
        FundamentalShapePreset p_preset,
        T p_scale = static_cast<T>(1.0)
    );

    // ========================================================================
    // Reset & Mode Configuration
    // ========================================================================

    /** @brief Rebuilds the prototile from a 17-Wallpaper group and shape preset. */
    void reset_from_wallpaper_group(
        WallpaperGroupId p_group,
        FundamentalShapePreset p_preset = FundamentalShapePreset::TACTILE_DEFAULT
    ) noexcept;

    /** @brief Rebuilds the prototile from an explicit Tactile `IH` type ID (`1..93`). */
    bool reset_from_ih_type(uint8_t p_ih_type) noexcept;

    [[nodiscard]] constexpr TilingAuthoringMode get_authoring_mode() const noexcept { return authoring_mode_; }
    [[nodiscard]] constexpr WallpaperGroupId get_wallpaper_group() const noexcept { return wallpaper_group_; }
    [[nodiscard]] constexpr uint8_t get_tactile_ih_type() const noexcept { return tactile_ih_type_; }
    [[nodiscard]] constexpr FundamentalShapePreset get_shape_preset() const noexcept { return shape_preset_; }
    void set_shape_preset(FundamentalShapePreset p_preset) noexcept;

    // ========================================================================
    // Tactile Shape Parameters (0..6 Vertex Parameters)
    // ========================================================================

    [[nodiscard]] constexpr uint8_t get_parameter_count() const noexcept { return baked_.num_params; }
    [[nodiscard]] std::span<const T> get_parameters() const noexcept {
        return std::span<const T>(baked_.parameters.data(), baked_.num_params);
    }
    void set_parameters(std::span<const T> p_params) noexcept;
    void set_parameter(size_t p_index, T p_value) noexcept;
    [[nodiscard]] T get_parameter(size_t p_index) const noexcept;

    // ========================================================================
    // Lattice Transform & Explicit Symmetry Element Handles
    // ========================================================================

    void set_lattice_transform(
        const Vec2 &p_scale,
        T p_rotation_rad = static_cast<T>(0.0),
        const Vec2 &p_origin = Vec2(static_cast<T>(0.0))
    ) noexcept;

    [[nodiscard]] constexpr Vec2 get_lattice_scale() const noexcept { return lattice_scale_; }
    [[nodiscard]] constexpr T get_lattice_rotation_rad() const noexcept { return lattice_rotation_rad_; }
    [[nodiscard]] constexpr Vec2 get_lattice_origin() const noexcept { return lattice_origin_; }
    [[nodiscard]] constexpr const LatticeBasis2DPOD<T> &get_lattice_basis() const noexcept { return baked_.lattice_basis; }

    [[nodiscard]] constexpr const HandlesPOD &get_symmetry_handles() const noexcept { return symmetry_handles_; }
    void set_symmetry_handles(const HandlesPOD &p_handles) noexcept;

    // ========================================================================
    // Custom `Spline2D` Escher Edge Curves (`J`, `U`, `S`, `I`)
    // ========================================================================

    [[nodiscard]] constexpr uint8_t get_edge_shape_count() const noexcept { return baked_.num_edge_shapes; }
    [[nodiscard]] constexpr uint8_t get_edge_shape_id(size_t p_edge_index) const noexcept {
        return (p_edge_index < baked_.num_vertices) ? baked_.edges[p_edge_index].edge_shape_id : 0u;
    }
    [[nodiscard]] TactileEdgeShape get_edge_shape_constraint(uint8_t p_edge_shape_id) const noexcept;

    void set_edge_spline(uint8_t p_edge_shape_id, const Spline2 &p_canonical_spline);
    [[nodiscard]] bool has_edge_spline(uint8_t p_edge_shape_id) const noexcept;
    [[nodiscard]] const Spline2 *get_edge_spline(uint8_t p_edge_shape_id) const noexcept;
    void clear_edge_spline(uint8_t p_edge_shape_id) noexcept;
    void clear_all_edge_splines() noexcept;
    [[nodiscard]] bool has_any_custom_edge_spline() const noexcept;

    // ========================================================================
    // Prototile Geometry, Aspect Transforms & Quotient Adjacency Queries
    // ========================================================================

    [[nodiscard]] constexpr const BakedPOD &get_baked_prototile() const noexcept { return baked_; }
    [[nodiscard]] constexpr uint8_t get_vertex_count() const noexcept { return baked_.num_vertices; }
    [[nodiscard]] constexpr uint8_t get_aspect_count() const noexcept { return baked_.num_aspects; }

    [[nodiscard]] std::span<const Vec2> get_base_prototile_vertices() const noexcept {
        return std::span<const Vec2>(baked_.base_vertices.data(), baked_.num_vertices);
    }

    /** @brief Returns the prototile boundary polygon with `J/U/S/I` `Spline2D` edge curves applied. */
    [[nodiscard]] std::span<const Vec2> get_deformed_prototile_outline(int p_subdivisions_per_edge = 12) const;

    /** @brief Returns ear-clipped triangle indices for `get_deformed_prototile_outline`. */
    [[nodiscard]] std::span<const uint32_t> get_deformed_prototile_triangles(int p_subdivisions_per_edge = 12) const;

    /** @brief Computes the world-space 3x3 affine matrix for tile instance `(p_t1, p_t2, p_aspect)`. */
    [[nodiscard]] Mat3 get_cell_world_matrix(int32_t p_t1, int32_t p_t2, uint8_t p_aspect) const noexcept;

    /** @brief Computes the `TileTransformPOD` for tile `(p_t1, p_t2, p_aspect)`. */
    [[nodiscard]] TileTransformPOD get_cell_transform_pod(
        int32_t p_t1,
        int32_t p_t2,
        uint8_t p_aspect,
        uint32_t p_cell_id = 0xFFFFFFFFu,
        uint16_t p_generation = 0u
    ) const noexcept;

    /** @brief Transforms prototile vertices into world space for `(p_t1, p_t2, p_aspect)`. */
    [[nodiscard]] std::vector<Vec2> get_cell_world_polygon(
        int32_t p_t1,
        int32_t p_t2,
        uint8_t p_aspect,
        bool p_use_deformed_edges = false,
        int p_subdivisions_per_edge = 12,
        bool p_enforce_ccw = true
    ) const;

    /** @brief Evaluates the Tactile 3-coloring index (0, 1, or 2) in O(1). */
    [[nodiscard]] uint8_t get_colour(int32_t p_t1, int32_t p_t2, uint8_t p_aspect) const noexcept;

    /** @brief O(1) Quotient-Graph neighbor step lookup across local edge `p_edge_slot`. */
    [[nodiscard]] bool step_to_neighbor(
        int32_t p_t1,
        int32_t p_t2,
        uint8_t p_aspect,
        uint8_t p_edge_slot,
        int32_t &r_next_t1,
        int32_t &r_next_t2,
        uint8_t &r_next_aspect,
        uint8_t *r_shared_edge_slot = nullptr
    ) const noexcept;

    /** @brief Locates the cell `(r_t1, r_t2, r_aspect)` containing `p_world_point` in O(1) time. */
    [[nodiscard]] bool locate_cell_at_world_point(
        const Vec2 &p_world_point,
        int32_t &r_t1,
        int32_t &r_t2,
        uint8_t &r_aspect
    ) const noexcept;

    // ========================================================================
    // Analytical Region Enumeration & Multi-Modal `Spline2D` Fill
    // ========================================================================

    /** @brief Fills an axis-aligned 2D bounding box analytically via lattice scanline conversion. */
    [[nodiscard]] TilingRegionFillResult<T> fill_region_aabb(
        const AABB2D<T> &p_bounds,
        const Vec2 &p_seed_point = Vec2(static_cast<T>(0.0))
    ) const;

    /** @brief Fills one or more closed `Spline2D` boundary contours using `p_coverage_mode`. */
    [[nodiscard]] TilingRegionFillResult<T> fill_spline_region(
        std::span<const Spline2> p_region_splines,
        const Vec2 &p_seed_point = Vec2(static_cast<T>(0.0)),
        TilingCoverageMode p_coverage_mode = TilingCoverageMode::INCLUDE_STRADDLING,
        int p_spline_subdivisions = 12
    ) const;
};

} // namespace ideam::core
