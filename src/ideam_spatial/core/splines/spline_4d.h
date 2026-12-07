#pragma once

/**
 * @file spline_4d.h
 * @brief 4D curve container supporting `(XYZ + W)` Bishop frames and perceptual HSVA color gradients.
 */

#include "export.h"
#include "core/splines/spline_base.h"
#include "core/geometry/parallel_transport_3d.h"

#include <span>
#include <vector>

namespace ideam::core {

/**
 * @brief 4D spline for 3D paths with a scalar `W` scale/roll attribute or 4-channel RGBA/HSVA gradients.
 */
template <typename T = float>
class IDEAM_SPATIAL_API Spline4D : public SplineBase<4, T> {
public:
    using VecType   = typename SplineBase<4, T>::VecType;
    using Vec3Type  = glm::vec<3, T>;
    using FrameType = CurveFrame3DPOD<T>;

    Spline4D() = default;
    ~Spline4D() override = default;

    /**
     * @brief Generates 3D Rotation-Minimizing Bishop Frames along the `XYZ` spatial track,
     *        applying `W` as cross-section scale (`p_w_is_roll == false`) or axial roll in radians.
     */
    [[nodiscard]] std::vector<FrameType> compute_bishop_frames(
        int p_subdivisions_per_section = 10,
        const Vec3Type& p_initial_up = Vec3Type(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0)),
        bool p_w_is_roll = false
    ) const;

    /**
     * @brief Rotates the `XYZ` components around the 3D bounding-box center while preserving `W`.
     * @param p_euler_angles Rotation in radians `(X, Y, Z)`.
     */
    void rotate_spline(const Vec3Type& p_euler_angles);

    /**
     * @brief Scales the `XYZ` components relative to the 3D bounding-box center while preserving `W`.
     */
    void scale_spline(const Vec3Type& p_scale);

    /**
     * @brief Converts RGBA color stops to HSVA and builds a Catmull-Rom 4D gradient spline.
     */
    [[nodiscard]] static Spline4D<T> create_gradient(std::span<const VecType> p_colors);
};

} // namespace ideam::core
