#pragma once

/**
 * @file dual_contouring_3d.h
 * @brief Pure C++26 all-quad Dual Contouring / Surface Nets iso-surface mesher (`DualContouring3D<T>`).
 *
 * Compiles any compiled `CSGSplineTree3D<T>` into a watertight all-quad `SurfaceQuadMesh3D<T>`
 * via adaptive sign-change cell placement, Hermite edge-crossing + Newton projection, and
 * dual quad emission across sign-change grid edges.
 *
 * @note Thread-safety: `polygonize_csg_tree` is stateless and thread-safe when `p_tree` is
 *       already compiled and immutable.
 */

#include "export.h"
#include "core/mesh/surface_common.h"
#include "core/splines/csg_spline_3d.h"

#include <glm/glm.hpp>

#include <cstdint>

namespace ideam::core {

/**
 * @brief All-quad dual contouring polygonizer for compiled spline CSG SDF trees.
 */
template <FloatingPointScalar T = float>
class IDEAM_SPATIAL_API DualContouring3D {
public:
    using Vec3 = glm::vec<3, T>;

    /**
     * @brief Extracts an all-quad watertight `SurfaceQuadMesh3D<T>` from a compiled `CSGSplineTree3D<T>`.
     * @param p_tree Compiled postfix CSG SDF tree.
     * @param p_base_resolution Voxel count along the longest AABB axis at LOD 0 (`8..56`).
     * @param p_lod_level LOD downsampling level (`0..3`).
     * @param p_patch_id Patch tag stamped onto emitted vertices and quads.
     * @return Extracted quad mesh (empty if `p_tree` is invalid or has no bounds).
     */
    [[nodiscard]] static SurfaceQuadMesh3D<T> polygonize_csg_tree(
        const CSGSplineTree3D<T> &p_tree,
        uint32_t p_base_resolution = 24u,
        uint8_t p_lod_level = 0u,
        uint32_t p_patch_id = 0u
    );
};

} // namespace ideam::core
