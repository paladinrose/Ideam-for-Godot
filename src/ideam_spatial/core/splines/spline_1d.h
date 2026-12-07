#pragma once

/**
 * @file spline_1d.h
 * @brief Single-dimensional curve container (`Spline1D<T>`) for easing, envelopes, and reversible root-finding.
 */

#include "export.h"
#include "core/splines/spline_base.h"

#include <vector>

namespace ideam::core {

/**
 * @brief 1D scalar spline supporting multi-modal inverse root-finding (`get_percents_at_value`).
 */
template <typename T = float>
class IDEAM_SPATIAL_API Spline1D : public SplineBase<1, T> {
public:
    using VecType = typename SplineBase<1, T>::VecType;

    Spline1D() = default;
    ~Spline1D() override = default;

    /**
     * @brief Solves for all normalized global percentages `t in [0, 1]` where `f(t) == p_value`.
     * @param p_value Target scalar output value.
     * @param p_samples Number of bisection iterations per root bracket.
     * @param p_weighted True for weighted parameter space, false for arc-length distance space.
     * @return Sorted deduplicated list of normalized percentages where the curve crosses `p_value`.
     */
    [[nodiscard]] std::vector<T> get_percents_at_value(
        T p_value,
        int p_samples = 10,
        bool p_weighted = true
    ) const;

    /**
     * @brief Returns the minimum value along the spline.
     * @param p_use_smoothed If true, evaluates smoothed samples to capture cubic overshoot extrema.
     */
    [[nodiscard]] T get_min_value(bool p_use_smoothed = false) const noexcept;

    /**
     * @brief Returns the maximum value along the spline.
     * @param p_use_smoothed If true, evaluates smoothed samples to capture cubic overshoot extrema.
     */
    [[nodiscard]] T get_max_value(bool p_use_smoothed = false) const noexcept;

    /**
     * @brief Creates a normalized linear spline rising from 0 to 1.
     */
    [[nodiscard]] static Spline1D<T> create_zero_to_one();

    /**
     * @brief Creates a normalized linear spline falling from 1 to 0.
     */
    [[nodiscard]] static Spline1D<T> create_one_to_zero();

    /**
     * @brief Creates a spline with `p_count` points distributed linearly from 0 to 1.
     */
    [[nodiscard]] static Spline1D<T> create_equidistant(size_t p_count, CurveType p_type = CurveType::LINEAR);
};

} // namespace ideam::core
