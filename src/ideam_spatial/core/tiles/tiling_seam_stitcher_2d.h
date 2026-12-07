#pragma once

/**
 * @file tiling_seam_stitcher_2d.h
 * @brief Multi-group priority masking, quad-bridge seam synthesis, topological CSG seam welding,
 *        and curvilinear metric morphing (`ideam_spatial/core/tiles/`).
 *
 * @note Thread-safety: Stateless utility functions; safe for concurrent invocation on independent regions.
 */

#include "export.h"
#include "core/geometry/csg_2d.h"
#include "core/geometry/polygon_math_2d.h"
#include "core/splines/spline_2d.h"
#include "core/tiles/tile_common.h"
#include "core/tiles/tiling_region_2d.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core {

/**
 * @brief Pure C++26 seam-stitching utilities merging multiple `TilingRegion2D<T>` layers.
 */
template <FloatingPointScalar T = float>
struct IDEAM_SPATIAL_API TilingSeamStitcher2D {
    using Vec2    = glm::vec<2, T>;
    using Spline2 = Spline2D<T>;
    using Region  = TilingRegion2D<T>;

    /**
     * @brief Merges `p_subordinate` into `r_dominant`, preserving `r_dominant` wherever the two
     *        regions overlap and stitching the seam via `p_stitch_mode`.
     * @param r_dominant Dominant (higher-priority) region modified in-place.
     * @param p_subordinate Incoming (lower-priority) region to prune and stitch.
     * @param p_stitch_mode Seam stitching algorithm.
     * @param p_explicit_seam_spline Optional explicit seam curve (uses `r_dominant` borders if null).
     * @param p_max_bridge_span Maximum bridge span distance (0 = auto-estimate from edge length).
     */
    static void merge_into_dominant(
        Region &r_dominant,
        const Region &p_subordinate,
        TilingStitchMode p_stitch_mode = TilingStitchMode::QUAD_BRIDGE,
        const Spline2 *p_explicit_seam_spline = nullptr,
        T p_max_bridge_span = static_cast<T>(0.0)
    );

    /**
     * @brief Sorts `p_regions` by `p_priorities` and iteratively stitches all layers into one region.
     * @param p_regions Input tiling regions.
     * @param p_priorities Optional per-region priorities (defaults to region's internal priority).
     * @param p_stitch_mode Seam stitching algorithm.
     * @param p_max_bridge_span Maximum bridge span distance (0 = auto-estimate).
     * @return Unified composite `TilingRegion2D<T>`.
     */
    [[nodiscard]] static Region populate_composite_region(
        std::span<const Region> p_regions,
        std::span<const int32_t> p_priorities = {},
        TilingStitchMode p_stitch_mode = TilingStitchMode::QUAD_BRIDGE,
        T p_max_bridge_span = static_cast<T>(0.0)
    );
};

} // namespace ideam::core
