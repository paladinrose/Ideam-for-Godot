#pragma once

/**
 * @file mesh_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamMesh` (`ideam_spatial`).
 *
 * Registers the `"IdeamMesh"` `TaskDomainPack` (24 Transform, 4 Query, 3 Metadata = 31 DOD mesh tasks)
 * with `IdeamTaskRegistry` in `ideam_foundation` at `MODULE_INITIALIZATION_LEVEL_SCENE` and
 * cleanly detaches factories during module teardown.
 */

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Stable logic IDs for `IdeamMesh` Metadata tasks.
 */
enum class MeshMetadataLogicId : uint32_t {
    GEODESIC_RING          = 0,
    LOD_TIER               = 1,
    MESH_CONNECTED_ISLANDS = 2,
    COUNT                  = 3
};

/**
 * @brief Stable logic IDs for `IdeamMesh` Query tasks.
 */
enum class MeshQueryLogicId : uint32_t {
    BACKFACE_AND_SILHOUETTE = 0,
    MESH_EDGE_STRAIN        = 1,
    RAY_TRIANGLE_INTERSECT  = 2,
    SWEPT_SPHERE_SURFACE    = 3,
    COUNT                   = 4
};

/**
 * @brief Stable logic IDs for `IdeamMesh` Transform tasks.
 */
enum class MeshTransformLogicId : uint32_t {
    ARMOR_SPALL_PEEL           = 0,
    BOUNDS_EXTRACTION          = 1,
    EDGE_SPLIT_TEAR            = 2,
    FACE_CENTER_AND_AREA       = 3,
    MESH_ATTRIBUTE_REGION_COMMIT = 4,
    MESH_BOUNDS_SYNC           = 5,
    MESH_HOLE_PUNCH_BOOLEAN    = 6,
    MESH_LAPLACIAN_CURVATURE   = 7,
    MESH_SKIN_REGION_COMMIT    = 8,
    MESH_STREAM_PACK           = 9,
    MESH_STREAM_UNPACK         = 10,
    MESH_SURFACE_EXPORT        = 11,
    MESH_SURFACE_IMPORT        = 12,
    MESH_SURFACE_SCATTER       = 13,
    MESH_UV_PROJECTION         = 14,
    MESH_VERTEX_COLOR_MAP      = 15,
    MESH_VERTEX_DEFORM         = 16,
    MESH_VERTEX_REGION_COMMIT  = 17,
    MULTI_MESH_BUFFER_SYNC     = 18,
    NORMAL_RECALC              = 19,
    PLANAR_MESH_SLICE          = 20,
    QUADRIC_MESH_DECIMATE      = 21,
    TANGENT_RECALC             = 22,
    VORONOI_MESH_FRACTURE      = 23,
    IMPOSTOR_ANGLE_PACK        = 24,
    COUNT                      = 25
};

/**
 * @brief Registers the `"IdeamMesh"` domain pack, UI generators, and runtime task factories
 *        with `ideam::core::IdeamTaskRegistry`.
 */
void register_mesh_task_domain();

/**
 * @brief Clears `"IdeamMesh"` domain callbacks from `ideam::core::IdeamTaskRegistry`
 *        prior to `ideam_spatial` DLL unload.
 */
void unregister_mesh_task_domain();

} // namespace ideam::godot_ext
