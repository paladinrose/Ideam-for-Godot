#pragma once

/**
 * @file spline_2d.h
 * @brief 2D curve and closed-polygon spline container backed by `PolygonMath2D` and `CSGMath2D`.
 */

#include "export.h"
#include "core/splines/spline_base.h"
#include "core/geometry/polygon_math_2d.h"
#include "core/geometry/csg_2d.h"

#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core {

/**
 * @brief 2D spatial spline supporting polygon containment, area, centroid, triangulation, and convex clipping.
 */
template <typename T = float>
class IDEAM_SPATIAL_API Spline2D : public SplineBase<2, T> {
public:
    using VecType = typename SplineBase<2, T>::VecType;

    Spline2D() = default;
    ~Spline2D() override = default;

    // --- 2D Polygon & Boundary Wrappers ---

    [[nodiscard]] bool contains_point(const VecType& p_point, int p_subdivisions = 10) const;
    [[nodiscard]] T get_area(int p_subdivisions = 10) const;
    [[nodiscard]] T get_abs_area(int p_subdivisions = 10) const;
    [[nodiscard]] T get_perimeter(int p_subdivisions = 10) const;
    [[nodiscard]] VecType get_centroid(int p_subdivisions = 10) const;
    [[nodiscard]] AABB2D<T> compute_aabb(int p_subdivisions = 10) const;
    [[nodiscard]] std::vector<uint32_t> triangulate(int p_subdivisions = 10) const;

    /**
     * @brief Clips this closed 2D spline polygon against a convex clip polygon via Sutherland-Hodgman.
     */
    [[nodiscard]] std::vector<VecType> clip_with_convex_polygon(
        std::span<const VecType> p_convex_clip,
        int p_subdivisions = 10
    ) const;

    // --- 2D Spatial Transformations ---

    /**
     * @brief Rotates all control points and handles around the 2D bounding-box center by `p_angle_rad`.
     */
    void rotate_spline(T p_angle_rad);

    /**
     * @brief Scales all control points and handles relative to the 2D bounding-box center.
     */
    void scale_spline(const VecType& p_scale);

    // --- 2D Shape Generators ---

    [[nodiscard]] static Spline2D<T> from_vertices(
        std::span<const VecType> p_vertices,
        bool p_wrap = true,
        CurveType p_type = CurveType::LINEAR
    );

    [[nodiscard]] static Spline2D<T> create_rectangle(const VecType& p_center, const VecType& p_size);
    [[nodiscard]] static Spline2D<T> create_regular_polygon(
        int p_sides = 3,
        T p_radius = static_cast<T>(0.5),
        T p_angle_offset = static_cast<T>(0.0)
    );
    [[nodiscard]] static Spline2D<T> create_star(
        int p_sides = 3,
        T p_outer_radius = static_cast<T>(0.5),
        T p_inner_radius = static_cast<T>(0.25),
        T p_angle_offset = static_cast<T>(0.0)
    );
};

} // namespace ideam::core
