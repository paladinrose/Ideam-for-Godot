#pragma once

/**
 * @file spline_3d.h
 * @brief 3D spatial curve container with rotation-minimizing Bishop frame generation and transforms.
 */

#include "export.h"
#include "core/splines/spline_base.h"
#include "core/geometry/parallel_transport_3d.h"

#include <vector>

namespace ideam::core {

/**
 * @brief 3D curve container supporting twist-free Wang Double-Reflection Bishop frames.
 */
template <typename T = float>
class IDEAM_SPATIAL_API Spline3D : public SplineBase<3, T> {
public:
    using VecType   = typename SplineBase<3, T>::VecType;
    using FrameType = CurveFrame3DPOD<T>;

    Spline3D() = default;
    ~Spline3D() override = default;

    /**
     * @brief Generates a twist-free sequence of Rotation-Minimizing Bishop Frames along the 3D spline
     *        using exact analytic section tangents.
     * @param p_subdivisions_per_section Sample steps per curved section (clamped to `>= 2`).
     * @param p_initial_up Reference up hint for the initial frame.
     * @return Contiguous array of `CurveFrame3DPOD<T>` frames along the curve.
     */
    [[nodiscard]] std::vector<FrameType> compute_bishop_frames(
        int p_subdivisions_per_section = 10,
        const VecType& p_initial_up = VecType(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0))
    ) const;

    /**
     * @brief Rotates all control points and handles around the spline's bounding-box center.
     * @param p_euler_angles Rotation in radians `(X, Y, Z)`.
     */
    void rotate_spline(const VecType& p_euler_angles);

    /**
     * @brief Scales all control points and handles relative to the spline's bounding-box center.
     */
    void scale_spline(const VecType& p_scale);
};

} // namespace ideam::core
