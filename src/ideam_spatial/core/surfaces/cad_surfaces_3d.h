#pragma once

/**
 * @file cad_surfaces_3d.h
 * @brief Pure C++26 CAD spline-driven surface primitives (`LoftSurface3D`, `RevolveSurface3D`,
 *        `BirailSweepSurface3D`).
 *
 * All three primitives emit unified `SurfaceFrame3DPOD<T>` queries and LOD-scalable all-quad
 * `SurfaceQuadMesh3D<T>` buffers compatible with `SurfaceNetwork3D`, `SubdivisionSurface3D`,
 * and `SurfaceMeshUpload`.
 *
 * @note Thread-safety: Evaluation and tessellation methods are `const` and thread-safe provided
 *       the underlying spline curves are not mutated concurrently.
 */

#include "export.h"
#include "core/mesh/surface_common.h"
#include "core/splines/spline_3d.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace ideam::core {

// ============================================================================
// 1. Loft / Ruled Surface (`LoftSurface3D<T>`)
// ============================================================================

/**
 * @brief Multi-section skinning and ruled surface across `2..N` `Spline3D<T>` cross-sections.
 */
template <FloatingPointScalar T = float>
class IDEAM_SPATIAL_API LoftSurface3D {
public:
    using Vec3  = glm::vec<3, T>;
    using Frame = SurfaceFrame3DPOD<T>;

private:
    std::vector<Spline3D<T>> sections_;
    bool ruled_linear_ = false; ///< `true` = straight ruled surface; `false` = smooth Catmull-Rom loft
    bool closed_v_     = false; ///< `true` = wraps last section smoothly back into the first section

public:
    LoftSurface3D() = default;
    ~LoftSurface3D() = default;

    void clear() { sections_.clear(); }
    [[nodiscard]] bool is_valid() const noexcept { return sections_.size() >= 2u; }

    void add_section(const Spline3D<T> &p_section) { sections_.push_back(p_section); }
    [[nodiscard]] const std::vector<Spline3D<T>> &sections() const noexcept { return sections_; }

    void set_ruled_linear(bool p_ruled) noexcept { ruled_linear_ = p_ruled; }
    [[nodiscard]] bool get_ruled_linear() const noexcept { return ruled_linear_; }

    void set_closed_v(bool p_closed) noexcept { closed_v_ = p_closed; }
    [[nodiscard]] bool get_closed_v() const noexcept { return closed_v_; }

    [[nodiscard]] Vec3 sample_position(T p_u, T p_v) const;
    [[nodiscard]] Frame sample_frame(T p_u, T p_v, uint32_t p_patch_id = 0u) const;
    [[nodiscard]] SurfaceQuadMesh3D<T> tessellate_quad_mesh(
        uint32_t p_base_u_divs = 16u,
        uint32_t p_base_v_divs = 12u,
        uint8_t p_lod_level = 0u,
        uint32_t p_patch_id = 0u
    ) const;
};

// ============================================================================
// 2. Surface of Revolution / Lathe (`RevolveSurface3D<T>`)
// ============================================================================

/**
 * @brief Surface of revolution / lathe spinning a `Spline3D<T>` profile around an axis with
 *        optional helical pitch.
 */
template <FloatingPointScalar T = float>
class IDEAM_SPATIAL_API RevolveSurface3D {
public:
    using Vec3  = glm::vec<3, T>;
    using Frame = SurfaceFrame3DPOD<T>;

private:
    Spline3D<T> profile_;
    Vec3 axis_origin_{static_cast<T>(0)};
    Vec3 axis_direction_{static_cast<T>(0), static_cast<T>(1), static_cast<T>(0)};
    T start_angle_rad_ = static_cast<T>(0);
    T sweep_angle_rad_ = static_cast<T>(6.28318530717958647692);
    T helical_pitch_   = static_cast<T>(0); ///< Axial translation per full `2 * pi` revolution

public:
    RevolveSurface3D() = default;
    ~RevolveSurface3D() = default;

    [[nodiscard]] bool is_valid() const noexcept { return profile_.get_point_count() >= 2u; }

    void set_profile(const Spline3D<T> &p_profile) { profile_ = p_profile; }
    [[nodiscard]] const Spline3D<T> &get_profile() const noexcept { return profile_; }

    void set_axis(const Vec3 &p_origin, const Vec3 &p_direction) noexcept;
    [[nodiscard]] Vec3 get_axis_origin() const noexcept { return axis_origin_; }
    [[nodiscard]] Vec3 get_axis_direction() const noexcept { return axis_direction_; }

    void set_angles_rad(T p_start, T p_sweep) noexcept {
        start_angle_rad_ = p_start;
        sweep_angle_rad_ = p_sweep;
    }
    [[nodiscard]] T get_start_angle_rad() const noexcept { return start_angle_rad_; }
    [[nodiscard]] T get_sweep_angle_rad() const noexcept { return sweep_angle_rad_; }

    void set_helical_pitch(T p_pitch) noexcept { helical_pitch_ = p_pitch; }
    [[nodiscard]] T get_helical_pitch() const noexcept { return helical_pitch_; }

    [[nodiscard]] Vec3 sample_position(T p_u, T p_v) const;
    [[nodiscard]] Frame sample_frame(T p_u, T p_v, uint32_t p_patch_id = 0u) const;
    [[nodiscard]] SurfaceQuadMesh3D<T> tessellate_quad_mesh(
        uint32_t p_base_u_divs = 24u,
        uint32_t p_base_v_divs = 12u,
        uint8_t p_lod_level = 0u,
        uint32_t p_patch_id = 0u
    ) const;
};

// ============================================================================
// 3. Two-Rail Sweep / Birail Surface (`BirailSweepSurface3D<T>`)
// ============================================================================

/**
 * @brief Classic CAD two-rail sweep (`Sweep2`) gliding and scaling a `Spline3D<T>` profile
 *        smoothly between two 3D guide rails.
 */
template <FloatingPointScalar T = float>
class IDEAM_SPATIAL_API BirailSweepSurface3D {
public:
    using Vec3  = glm::vec<3, T>;
    using Frame = SurfaceFrame3DPOD<T>;

private:
    Spline3D<T> rail_a_;
    Spline3D<T> rail_b_;
    Spline3D<T> profile_; ///< Profile curve defined across its endpoint span with Y = height, Z = forward offset
    bool maintain_height_scale_ = true;

public:
    BirailSweepSurface3D() = default;
    ~BirailSweepSurface3D() = default;

    [[nodiscard]] bool is_valid() const noexcept {
        return rail_a_.get_point_count() >= 2u &&
               rail_b_.get_point_count() >= 2u &&
               profile_.get_point_count() >= 2u;
    }

    void set_rails(const Spline3D<T> &p_rail_a, const Spline3D<T> &p_rail_b) {
        rail_a_ = p_rail_a;
        rail_b_ = p_rail_b;
    }
    void set_profile(const Spline3D<T> &p_profile) { profile_ = p_profile; }
    void set_maintain_height_scale(bool p_scale) noexcept { maintain_height_scale_ = p_scale; }
    [[nodiscard]] bool get_maintain_height_scale() const noexcept { return maintain_height_scale_; }

    [[nodiscard]] Vec3 sample_position(T p_u, T p_v) const;
    [[nodiscard]] Frame sample_frame(T p_u, T p_v, uint32_t p_patch_id = 0u) const;
    [[nodiscard]] SurfaceQuadMesh3D<T> tessellate_quad_mesh(
        uint32_t p_base_u_divs = 14u,
        uint32_t p_base_v_divs = 16u,
        uint8_t p_lod_level = 0u,
        uint32_t p_patch_id = 0u
    ) const;
};

} // namespace ideam::core
