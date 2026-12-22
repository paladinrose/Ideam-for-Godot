#pragma once

/**
 * @file sdf_mesh_baker.h
 * @brief Pure C++26 Marching Tetrahedra iso-surface extractor for `SDFBytecodeStream`.
 *
 * Produces outward-wound triangle meshes with analytic SDF gradient normals and triplanar
 * box-projected UVs, ready for `ArrayMesh` and `ConcavePolygonShape3D`/`ConvexPolygonShape3D`
 * collider baking inside `SDFVolumeNode3D` and `SDFFieldResource`.
 *
 * @note Layer isolation: Pure C++26 (`ideam_spatial/core/geometry/`), ZERO `godot-cpp` includes.
 * @note Thread-safety: `extract_sdf_surface_mesh()` is stateless and safe across worker threads
 *       against an immutable `SDFBytecodeStream`.
 */

#include "export.h"
#include "core/geometry/sdf_ir.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace ideam::core {

/**
 * @brief Extracted triangle mesh payload in local SDF space.
 */
struct SDFBakedMeshData {
    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::vec2> uvs;
    std::vector<int32_t>   indices;

    [[nodiscard]] bool empty() const noexcept { return indices.empty(); }
};

/**
 * @brief Extracts a manifold triangle surface at `p_iso_level` using 6-tetrahedra-per-voxel
 *        Marching Tetrahedra decomposition with outward-verified winding and analytic normals.
 *
 * @param p_stream Compiled SDF bytecode stream (base + delta ops).
 * @param p_bounds_min Local-space minimum corner of sampling AABB.
 * @param p_bounds_max Local-space maximum corner of sampling AABB.
 * @param p_resolution Voxel samples per axis (clamped to `[4, 64]`).
 * @param p_iso_level Iso-surface threshold (default `0.0f`).
 * @return Extracted positions, smooth outward unit normals, box-projected UVs, and triangle indices.
 */
[[nodiscard]] IDEAM_SPATIAL_API SDFBakedMeshData extract_sdf_surface_mesh(
    const SDFBytecodeStream &p_stream,
    const glm::vec3 &p_bounds_min,
    const glm::vec3 &p_bounds_max,
    int32_t p_resolution = 24,
    float p_iso_level = 0.0f
);

} // namespace ideam::core
