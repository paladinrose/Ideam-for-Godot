#pragma once

/**
 * @file spline_math.h
 * @brief Pure stateless mathematical evaluation kernels, analytic 1st/2nd derivatives,
 *        pre-baked Horner polynomial coefficient PODs, and shared DOD spline/rope PODs.
 *
 * @note Thread-safety: All PODs are trivially copyable and all evaluation kernels are pure
 *       `constexpr`/`noexcept` functions safe for parallel WorkerThreadPool or SIMD execution.
 */

#include "core/geometry/geometry_common.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

/**
 * @brief Supported interpolation modes for individual spline sections.
 */
enum class CurveType : uint8_t {
    LINEAR = 0,
    CATMULL_ROM,
    CUBIC_BEZIER,
    STEP,
    NONE
};

/**
 * @brief Pre-baked cubic polynomial coefficients in Horner form for a single spline section on `t in [0, 1]`.
 *
 * Evaluates `P(t) = ((c3 * t + c2) * t + c1) * t + c0` with branchless FMAs.
 * Unifies `LINEAR`, `CATMULL_ROM`, `CUBIC_BEZIER`, and `STEP` into a single representation.
 */
template <size_t N, FloatingPointScalar T = float>
struct alignas(16) SplineSegmentCoeffsPOD {
    using VecType = glm::vec<N, T>;

    VecType c3{static_cast<T>(0)};
    VecType c2{static_cast<T>(0)};
    VecType c1{static_cast<T>(0)};
    VecType c0{static_cast<T>(0)};

    /**
     * @brief Evaluates curve position at local section parameter `p_local_t in [0, 1]`.
     */
    [[nodiscard]] constexpr VecType evaluate(T p_local_t) const noexcept {
        return ((c3 * p_local_t + c2) * p_local_t + c1) * p_local_t + c0;
    }

    /**
     * @brief Evaluates first derivative `dP/dt_local` at `p_local_t in [0, 1]`.
     */
    [[nodiscard]] constexpr VecType evaluate_derivative(T p_local_t) const noexcept {
        return (c3 * (static_cast<T>(3.0) * p_local_t) + c2 * static_cast<T>(2.0)) * p_local_t + c1;
    }

    /**
     * @brief Evaluates second derivative `d^2P/dt_local^2` at `p_local_t in [0, 1]`.
     */
    [[nodiscard]] constexpr VecType evaluate_second_derivative(T p_local_t) const noexcept {
        return c3 * (static_cast<T>(6.0) * p_local_t) + c2 * static_cast<T>(2.0);
    }
};

/**
 * @brief Fixed-stride lookup table entry mapping a normalized global parameter bin `u in [0, 1]`
 *        directly to `(section_index, local_t_start + frac * local_t_slope)` in O(1) time.
 */
template <FloatingPointScalar T = float>
struct SplineParametricLUTEntryPOD {
    uint32_t section_index = 0u;
    T local_t_start        = static_cast<T>(0);
    T local_t_slope        = static_cast<T>(0);
};

#ifndef IDEAM_SPLINES_HEADER_POD_DEFINED
#define IDEAM_SPLINES_HEADER_POD_DEFINED

/**
 * @brief Cache-line-aligned (64-byte) master row descriptor for CSR-packed splines in DOD buffers.
 */
struct alignas(64) SplineHeaderPOD {
    uint32_t segment_offset          = 0u;          ///< Start index in segment coefficient buffer.
    uint32_t segment_count           = 0u;          ///< Number of cubic Horner sections.
    uint32_t weight_lut_offset       = 0u;          ///< Start index in weight LUT buffer.
    uint32_t distance_lut_offset     = 0u;          ///< Start index in arc-length distance LUT buffer.
    uint32_t lut_bin_count           = 64u;         ///< Number of LUT bins (default 64).
    uint32_t geom_polyline_slot      = 0xFFFFFFFFu; ///< Linked slot in GeometryDOD polyline slice buffer.
    uint32_t geom_frame_offset       = 0u;          ///< Linked start offset in GeometryDOD Bishop frame buffer.
    uint32_t geom_frame_count        = 0u;          ///< Number of Bishop frames written for this spline.
    float total_weight               = 0.0f;        ///< Sum of section weights.
    float total_length               = 0.0f;        ///< Total arc length.
    uint8_t dimension                = 3u;          ///< Spatial dimension (1, 2, 3, or 4).
    uint8_t is_wrap                  = 0u;          ///< Non-zero if closed loop.
    uint8_t w_channel_mode           = 0u;          ///< 0 = Scale, 1 = Roll (radians), 2 = RGBA/HSVA color.
    uint8_t subdivisions_per_section = 12u;         ///< Target subdivisions when flattening.
    glm::vec4 bounds_min{0.0f};                     ///< 4D AABB minimum corner.
};

static_assert(std::is_trivially_copyable_v<SplineHeaderPOD> &&
              std::is_standard_layout_v<SplineHeaderPOD>);
static_assert(sizeof(SplineHeaderPOD) == 64, "SplineHeaderPOD must be 64 bytes!");

#endif // IDEAM_SPLINES_HEADER_POD_DEFINED

/**
 * @brief Neutral 32-byte POD representing a single rope/chain solver link shared across
 *        `ideam_spatial` spline tasks and `ideam_runtime_sim` physics bridges without circular includes.
 */
struct alignas(16) SplineRopeLinkPOD {
    glm::vec3 position{0.0f};    ///< World/local link anchor position.
    float rest_length = 0.25f;   ///< Rest segment length to the next solver link (meters).
    uint64_t body_rid = 0ULL;    ///< Optional Godot PhysicsServer3D RID packed as uint64_t.
    uint32_t spline_slot = 0u;   ///< Owning spline header slot index.
    uint32_t link_index  = 0u;   ///< Zero-based link index along the rope chain.
};

static_assert(std::is_trivially_copyable_v<SplineSegmentCoeffsPOD<4, float>> &&
              std::is_standard_layout_v<SplineSegmentCoeffsPOD<4, float>>);
static_assert(sizeof(SplineSegmentCoeffsPOD<4, float>) == 64, "4D float SplineSegmentCoeffsPOD must be 64 bytes!");
static_assert(std::is_trivially_copyable_v<SplineParametricLUTEntryPOD<float>> &&
              std::is_standard_layout_v<SplineParametricLUTEntryPOD<float>>);
static_assert(sizeof(SplineParametricLUTEntryPOD<float>) == 12, "float SplineParametricLUTEntryPOD must be 12 bytes!");
static_assert(std::is_trivially_copyable_v<SplineRopeLinkPOD> &&
              std::is_standard_layout_v<SplineRopeLinkPOD>);
static_assert(sizeof(SplineRopeLinkPOD) == 32, "SplineRopeLinkPOD must be 32 bytes!");

/**
 * @brief Pure stateless math operations for N-dimensional Catmull-Rom, Cubic Bezier, and Horner baking.
 */
template <size_t N, FloatingPointScalar T = float>
struct SplineMath {
    using VecType   = glm::vec<N, T>;
    using CoeffsPOD = SplineSegmentCoeffsPOD<N, T>;

    /**
     * @brief Evaluates Catmull-Rom spline position on `t in [0, 1]` between anchors `p1` and `p2`.
     */
    [[nodiscard]] static constexpr VecType evaluate_catmull_rom(
        T t,
        const VecType& p0,
        const VecType& p1,
        const VecType& p2,
        const VecType& p3
    ) noexcept {
        const T t2 = t * t;
        const T t3 = t2 * t;

        return static_cast<T>(0.5) * (
            (-p0 + static_cast<T>(3.0) * p1 - static_cast<T>(3.0) * p2 + p3) * t3 +
            (static_cast<T>(2.0) * p0 - static_cast<T>(5.0) * p1 + static_cast<T>(4.0) * p2 - p3) * t2 +
            (-p0 + p2) * t +
            (static_cast<T>(2.0) * p1)
        );
    }

    /**
     * @brief Evaluates Catmull-Rom first derivative `dP/dt` on `t in [0, 1]`.
     */
    [[nodiscard]] static constexpr VecType evaluate_catmull_rom_derivative(
        T t,
        const VecType& p0,
        const VecType& p1,
        const VecType& p2,
        const VecType& p3
    ) noexcept {
        const T t2 = t * t;

        return static_cast<T>(0.5) * (
            (-p0 + static_cast<T>(3.0) * p1 - static_cast<T>(3.0) * p2 + p3) * (static_cast<T>(3.0) * t2) +
            (static_cast<T>(2.0) * p0 - static_cast<T>(5.0) * p1 + static_cast<T>(4.0) * p2 - p3) * (static_cast<T>(2.0) * t) +
            (-p0 + p2)
        );
    }

    /**
     * @brief Evaluates Catmull-Rom second derivative `d^2P/dt^2` on `t in [0, 1]`.
     */
    [[nodiscard]] static constexpr VecType evaluate_catmull_rom_second_derivative(
        T t,
        const VecType& p0,
        const VecType& p1,
        const VecType& p2,
        const VecType& p3
    ) noexcept {
        return (-p0 + static_cast<T>(3.0) * p1 - static_cast<T>(3.0) * p2 + p3) * (static_cast<T>(3.0) * t) +
               (static_cast<T>(2.0) * p0 - static_cast<T>(5.0) * p1 + static_cast<T>(4.0) * p2 - p3);
    }

    /**
     * @brief Evaluates Cubic Bezier position on `t in [0, 1]` with anchors `(p0, p3)` and handles `(p1, p2)`.
     */
    [[nodiscard]] static constexpr VecType evaluate_cubic_bezier(
        T t,
        const VecType& p0,
        const VecType& p1,
        const VecType& p2,
        const VecType& p3
    ) noexcept {
        const T u  = static_cast<T>(1.0) - t;
        const T u2 = u * u;
        const T u3 = u2 * u;
        const T t2 = t * t;
        const T t3 = t2 * t;

        return (u3 * p0) +
               (static_cast<T>(3.0) * u2 * t * p1) +
               (static_cast<T>(3.0) * u * t2 * p2) +
               (t3 * p3);
    }

    /**
     * @brief Evaluates Cubic Bezier first derivative `dP/dt` on `t in [0, 1]`.
     */
    [[nodiscard]] static constexpr VecType evaluate_cubic_bezier_derivative(
        T t,
        const VecType& p0,
        const VecType& p1,
        const VecType& p2,
        const VecType& p3
    ) noexcept {
        const T u  = static_cast<T>(1.0) - t;
        const T u2 = u * u;
        const T t2 = t * t;

        return (static_cast<T>(3.0) * u2 * (p1 - p0)) +
               (static_cast<T>(6.0) * u * t * (p2 - p1)) +
               (static_cast<T>(3.0) * t2 * (p3 - p2));
    }

    /**
     * @brief Evaluates Cubic Bezier second derivative `d^2P/dt^2` on `t in [0, 1]`.
     */
    [[nodiscard]] static constexpr VecType evaluate_cubic_bezier_second_derivative(
        T t,
        const VecType& p0,
        const VecType& p1,
        const VecType& p2,
        const VecType& p3
    ) noexcept {
        const T u = static_cast<T>(1.0) - t;
        return (static_cast<T>(6.0) * u * (p2 - static_cast<T>(2.0) * p1 + p0)) +
               (static_cast<T>(6.0) * t * (p3 - static_cast<T>(2.0) * p2 + p1));
    }

    /**
     * @brief Converts a 4-point resolved section `(p_a, p_b, p_c, p_d)` of any `CurveType`
     *        into canonical cubic polynomial coefficients `P(t) = ((c3 * t + c2) * t + c1) * t + c0`.
     * @note `p_b` is the start anchor `P(0)` and `p_c` is the end anchor `P(1)`.
     */
    [[nodiscard]] static constexpr CoeffsPOD bake_section_coefficients(
        CurveType p_type,
        const VecType& p_a,
        const VecType& p_b,
        const VecType& p_c,
        const VecType& p_d
    ) noexcept {
        CoeffsPOD coeffs{};
        switch (p_type) {
            case CurveType::CATMULL_ROM: {
                constexpr T half = static_cast<T>(0.5);
                coeffs.c3 = half * (-p_a + static_cast<T>(3.0) * p_b - static_cast<T>(3.0) * p_c + p_d);
                coeffs.c2 = half * (static_cast<T>(2.0) * p_a - static_cast<T>(5.0) * p_b + static_cast<T>(4.0) * p_c - p_d);
                coeffs.c1 = half * (-p_a + p_c);
                coeffs.c0 = p_b;
                break;
            }
            case CurveType::CUBIC_BEZIER: {
                const VecType& b0 = p_b;
                const VecType& b1 = p_a;
                const VecType& b2 = p_d;
                const VecType& b3 = p_c;
                coeffs.c3 = -b0 + static_cast<T>(3.0) * b1 - static_cast<T>(3.0) * b2 + b3;
                coeffs.c2 = static_cast<T>(3.0) * b0 - static_cast<T>(6.0) * b1 + static_cast<T>(3.0) * b2;
                coeffs.c1 = static_cast<T>(3.0) * (b1 - b0);
                coeffs.c0 = b0;
                break;
            }
            case CurveType::LINEAR: {
                coeffs.c3 = VecType(static_cast<T>(0));
                coeffs.c2 = VecType(static_cast<T>(0));
                coeffs.c1 = p_c - p_b;
                coeffs.c0 = p_b;
                break;
            }
            case CurveType::STEP:
            default: {
                coeffs.c3 = VecType(static_cast<T>(0));
                coeffs.c2 = VecType(static_cast<T>(0));
                coeffs.c1 = VecType(static_cast<T>(0));
                coeffs.c0 = p_b;
                break;
            }
        }
        return coeffs;
    }
};

} // namespace ideam::core
