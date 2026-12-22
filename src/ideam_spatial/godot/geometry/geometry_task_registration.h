#pragma once

/**
 * @file geometry_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamGeometry` (`ideam_spatial`).
 *
 * Registers the `"IdeamGeometry"` `TaskDomainPack` (11 Transform, 2 Query, 2 Metadata = 15 DOD geometry tasks)
 * with `IdeamTaskRegistry` in `ideam_foundation` at `MODULE_INITIALIZATION_LEVEL_SCENE` and
 * cleanly detaches factories during module teardown.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *GEOMETRY_TASK_DOMAIN_NAME   = "IdeamGeometry";
inline constexpr const char *GEOMETRY_TASK_MANIFEST_PATH = "res://addons/ideam/resources/geometry_task_manifest.tres";
inline constexpr int GEOMETRY_TASK_MANIFEST_VERSION      = 1;

/**
 * @brief Stable logic IDs for `IdeamGeometry` Metadata tasks.
 */
enum class GeometryMetadataLogicId : uint32_t {
    SPATIAL_HASH_PARTITION        = 0,
    VORONOI_SEED_REGION_PARTITION = 1,
    COUNT                         = 2
};

/**
 * @brief Stable logic IDs for `IdeamGeometry` Query tasks.
 */
enum class GeometryQueryLogicId : uint32_t {
    POLYGON_BOUNDARY_CULL         = 0,
    TENSOR_SINGULARITY_AND_SEED   = 1,
    COUNT                         = 2
};

/**
 * @brief Stable logic IDs for `IdeamGeometry` Transform tasks.
 */
enum class GeometryTransformLogicId : uint32_t {
    CONVEX_HULL_AND_OBB_FIT          = 0,
    CSG_CLIP_AND_SEAM_WELD           = 1,
    DELAUNAY_NAV_MESH_BUILD          = 2,
    POLYGON_TRIANGULATE_AND_OFFSET   = 3,
    SDF_FIELD_AND_CONTOUR            = 4,
    SDF_JUMP_FLOOD_EDT               = 5,
    SDF_MARCHING_CUBES_EXTRACT       = 6,
    SPATIAL_VORONOI_TERRITORY_CONTROL = 7,
    TENSOR_FIELD_EVALUATE_AND_EIGEN  = 8,
    TENSOR_HYPERSTREAMLINE_NETWORK   = 9,
    VORONOI_DELAUNAY_DUAL            = 10,
    SDF_BYTECODE_EVAL                = 11,
    VECTOR_TILE_DIRTY_EVAL           = 12,
    SDF_DELTA_COMPACT                = 13,
    COUNT                            = 14
};

/**
 * @brief Registers the `"IdeamGeometry"` domain pack, UI generators, and runtime task factories
 *        with `ideam::core::IdeamTaskRegistry`.
 */
void register_geometry_task_domain();

/**
 * @brief Clears `"IdeamGeometry"` domain callbacks from `ideam::core::IdeamTaskRegistry`
 *        prior to `ideam_spatial` DLL unload.
 */
void unregister_geometry_task_domain();

} // namespace ideam::godot_ext
