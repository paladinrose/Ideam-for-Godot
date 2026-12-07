#pragma once

/**
 * @file csg_spline_3d.h
 * @brief Pure C++26 hierarchical 3D spline CSG compiler & postfix SDF evaluator (`CSGSplineTree3D<T>`).
 *
 * Compiles spline cages, swept 3D spline tubes, and `SurfaceQuadMesh3D<T>` proxies into a flat
 * postfix bytecode buffer (`CSGSplineOpPod`) with zero heap allocations during `evaluate_sdf()`.
 *
 * @note Thread-safety: Once compiled via `compile()`, `evaluate_sdf`, `evaluate_gradient`,
 *       `is_point_inside`, and `classify_aabb` are `const noexcept` and safe on worker threads.
 */

#include "export.h"
#include "core/geometry/sdf_math.h"
#include "core/mesh/surface_common.h"
#include "core/splines/spline_3d.h"
#include "core/splines/spline_cage_3d.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <type_traits>
#include <utility>
#include <vector>

namespace ideam::core {

/**
 * @brief 3D SDF CSG boolean combination operations.
 */
enum class CSGSplineOperation3D : uint8_t {
    UNION             = 0, ///< `min(A, B)`
    INTERSECTION      = 1, ///< `max(A, B)`
    DIFFERENCE        = 2, ///< `max(A, -B)`
    XOR               = 3, ///< `max(min(A, B), -max(A, B))`
    SMOOTH_UNION      = 4, ///< Polynomial `smin(A, B, k)`
    SMOOTH_DIFFERENCE = 5  ///< Polynomial `smax(A, -B, k)`
};

/**
 * @brief Leaf geometry representation inside a compiled `CSGSplineTree3D`.
 */
enum class CSGSplineLeafKind : uint8_t {
    SPLINE_CAGE        = 0,
    SWEPT_TUBE         = 1,
    SURFACE_MESH_PROXY = 2
};

/**
 * @brief 3D AABB cell classification relative to the compiled CSG zero-level isosurface.
 */
enum class ClipClassification3D : uint8_t {
    FULLY_OUTSIDE       = 0,
    FULLY_INSIDE        = 1,
    STRADDLING_BOUNDARY = 2
};

/**
 * @brief Postfix CSG instruction opcode.
 */
enum class CSGSplineBytecodeKind : uint8_t {
    PUSH_LEAF  = 0,
    COMBINE_OP = 1
};

/**
 * @brief Cache-friendly 16-byte postfix CSG instruction POD.
 */
struct alignas(16) CSGSplineOpPod {
    CSGSplineBytecodeKind kind = CSGSplineBytecodeKind::PUSH_LEAF;
    CSGSplineOperation3D op    = CSGSplineOperation3D::UNION;
    uint8_t invert_result      = 0u;
    uint8_t reserved           = 0u;
    uint32_t leaf_index        = 0u;
    float smooth_k             = 0.0f;
    float pad                  = 0.0f;
};
static_assert(std::is_trivially_copyable_v<CSGSplineOpPod> &&
              std::is_standard_layout_v<CSGSplineOpPod>);
static_assert(sizeof(CSGSplineOpPod) == 16, "CSGSplineOpPod must be 16 bytes.");

/**
 * @brief Pre-baked triangle with outward unit normal for triangle-shell SDF evaluation.
 */
template <FloatingPointScalar T = float>
struct CSGSplineTriangle {
    glm::vec<3, T> a{static_cast<T>(0)};
    glm::vec<3, T> b{static_cast<T>(0)};
    glm::vec<3, T> c{static_cast<T>(0)};
    glm::vec<3, T> normal{static_cast<T>(0), static_cast<T>(1), static_cast<T>(0)};
};

/**
 * @brief Compiled CSG leaf volume storing transform matrices, bounds, and SDF acceleration data.
 */
template <FloatingPointScalar T = float>
struct IDEAM_SPATIAL_API CSGSplineLeaf3D {
    using Vec3 = glm::vec<3, T>;
    using Mat4 = glm::mat<4, 4, T>;

    CSGSplineLeafKind kind = CSGSplineLeafKind::SPLINE_CAGE;
    Mat4 local_to_root     = Mat4(static_cast<T>(1));
    Mat4 root_to_local     = Mat4(static_cast<T>(1));
    Vec3 local_aabb_min{static_cast<T>(0)};
    Vec3 local_aabb_max{static_cast<T>(0)};
    Vec3 root_aabb_min{static_cast<T>(0)};
    Vec3 root_aabb_max{static_cast<T>(0)};
    T uniform_scale_approx = static_cast<T>(1);
    bool invert_volume     = false;

    std::vector<CSGSplineTriangle<T>> triangles; ///< Used by `SPLINE_CAGE` & `SURFACE_MESH_PROXY`.
    std::vector<Vec3> tube_points;               ///< Used by `SWEPT_TUBE`.
    T tube_radius = static_cast<T>(0.15);

    /**
     * @brief Evaluates the signed distance to this leaf at `p_root_pos` in root space.
     */
    [[nodiscard]] T evaluate_sdf_root(const Vec3 &p_root_pos) const noexcept;
};

/**
 * @brief Recursive authoring descriptor passed into `CSGSplineTree3D::compile()`.
 */
template <FloatingPointScalar T = float>
struct CSGSplineNodeDesc {
    using Vec3 = glm::vec<3, T>;
    using Mat4 = glm::mat<4, 4, T>;

    CSGSplineOperation3D operation = CSGSplineOperation3D::UNION;
    T smooth_blend_radius          = static_cast<T>(0.08);
    bool enabled                   = true;
    bool invert_volume             = false;
    bool has_own_operand           = false;
    CSGSplineLeafKind leaf_kind    = CSGSplineLeafKind::SPLINE_CAGE;
    Mat4 local_to_root             = Mat4(static_cast<T>(1));

    SplineCageVolume3D<T> cage;
    Spline3D<T> tube_spline;
    T tube_radius                  = static_cast<T>(0.15);
    uint32_t sample_subdivisions   = 10u;
    SurfaceQuadMesh3D<T> mesh_proxy;

    std::vector<CSGSplineNodeDesc<T>> children;
};

/**
 * @brief Compiled postfix 3D spline CSG evaluator and cell classifier.
 */
template <FloatingPointScalar T = float>
class IDEAM_SPATIAL_API CSGSplineTree3D {
public:
    using Vec3 = glm::vec<3, T>;
    using Mat4 = glm::mat<4, 4, T>;

private:
    std::vector<CSGSplineLeaf3D<T>> leaves_;
    std::vector<CSGSplineOpPod> ops_;
    Vec3 root_aabb_min_{static_cast<T>(0)};
    Vec3 root_aabb_max_{static_cast<T>(0)};
    bool has_valid_bounds_ = false;

    uint32_t _add_leaf_from_desc(const CSGSplineNodeDesc<T> &p_desc);
    bool _compile_node(const CSGSplineNodeDesc<T> &p_desc);
    void _expand_root_bounds(const Vec3 &p_min, const Vec3 &p_max) noexcept;

public:
    CSGSplineTree3D() = default;
    ~CSGSplineTree3D() = default;

    void clear();

    /**
     * @brief Compiles a recursive `CSGSplineNodeDesc` hierarchy into flat postfix bytecode.
     * @return `true` if at least one active operand leaf was compiled.
     */
    bool compile(const CSGSplineNodeDesc<T> &p_root);

    [[nodiscard]] bool is_valid() const noexcept { return !ops_.empty() && !leaves_.empty(); }
    [[nodiscard]] size_t get_leaf_count() const noexcept { return leaves_.size(); }
    [[nodiscard]] size_t get_op_count() const noexcept { return ops_.size(); }
    [[nodiscard]] const std::vector<CSGSplineLeaf3D<T>> &leaves() const noexcept { return leaves_; }
    [[nodiscard]] const std::vector<CSGSplineOpPod> &ops() const noexcept { return ops_; }

    [[nodiscard]] bool has_bounds() const noexcept { return has_valid_bounds_; }
    [[nodiscard]] Vec3 get_bounds_min() const noexcept { return root_aabb_min_; }
    [[nodiscard]] Vec3 get_bounds_max() const noexcept { return root_aabb_max_; }

    /**
     * @brief Evaluates the compiled CSG signed distance at `p_root_pos`.
     */
    [[nodiscard]] T evaluate_sdf(const Vec3 &p_root_pos) const noexcept;

    /**
     * @brief Evaluates the normalized central-difference SDF gradient at `p_root_pos`.
     */
    [[nodiscard]] Vec3 evaluate_gradient(
        const Vec3 &p_root_pos,
        T p_epsilon = static_cast<T>(1e-3)
    ) const noexcept;

    /**
     * @brief Returns `true` when `p_root_pos` lies inside or on the CSG zero-level surface.
     */
    [[nodiscard]] bool is_point_inside(const Vec3 &p_root_pos) const noexcept {
        return evaluate_sdf(p_root_pos) <= static_cast<T>(0);
    }

    /**
     * @brief Classifies an axis-aligned 3D cell against the CSG field using Lipschitz bound `|grad(d)| <= 1`.
     */
    [[nodiscard]] ClipClassification3D classify_aabb(
        const Vec3 &p_box_min,
        const Vec3 &p_box_max
    ) const noexcept;

    /**
     * @brief Extracts approximate intersection seam segments where two or more leaf volumes'
     *        zero-level surfaces cross.
     */
    [[nodiscard]] std::vector<std::pair<Vec3, Vec3>> extract_intersection_seam_segments(
        uint32_t p_grid_res = 20u
    ) const;
};

} // namespace ideam::core
