#include "godot/geometry/geometry_task_registration.h"

#include "core/geometry/metadata_logic/spatial_hash_partition_metadata_logic.h"
#include "core/geometry/metadata_logic/voronoi_seed_region_partition_metadata_logic.h"
#include "core/geometry/query_logic/polygon_boundary_cull_query_logic.h"
#include "core/geometry/query_logic/tensor_singularity_and_seed_query_logic.h"
#include "core/geometry/transform_logic/convex_hull_and_obb_fit_transform_logic.h"
#include "core/geometry/transform_logic/csg_clip_and_seam_weld_transform_logic.h"
#include "core/geometry/transform_logic/delaunay_nav_mesh_build_transform_logic.h"
#include "core/geometry/transform_logic/polygon_triangulate_and_offset_transform_logic.h"
#include "core/geometry/transform_logic/sdf_bytecode_eval_transform_logic.h"
#include "core/geometry/transform_logic/sdf_delta_compact_transform_logic.h"
#include "core/geometry/transform_logic/sdf_field_and_contour_transform_logic.h"
#include "core/geometry/transform_logic/vector_tile_dirty_eval_transform_logic.h"
#include "core/geometry/transform_logic/sdf_jump_flood_edt_transform_logic.h"
#include "core/geometry/transform_logic/sdf_marching_cubes_extract_transform_logic.h"
#include "core/geometry/transform_logic/spatial_voronoi_territory_control_transform_logic.h"
#include "core/geometry/transform_logic/tensor_field_evaluate_and_eigen_transform_logic.h"
#include "core/geometry/transform_logic/tensor_hyperstreamline_network_transform_logic.h"
#include "core/geometry/transform_logic/voronoi_delaunay_dual_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_geometry_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ConvexHullAndOBBFitTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::CONVEX_HULL_AND_OBB_FIT));
    detail::populate_logic_ui_entry<CSGClipAndSeamWeldTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::CSG_CLIP_AND_SEAM_WELD));
    detail::populate_logic_ui_entry<DelaunayNavMeshBuildTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::DELAUNAY_NAV_MESH_BUILD));
    detail::populate_logic_ui_entry<PolygonTriangulateAndOffsetTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::POLYGON_TRIANGULATE_AND_OFFSET));
    detail::populate_logic_ui_entry<SDFFieldAndContourTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::SDF_FIELD_AND_CONTOUR));
    detail::populate_logic_ui_entry<SDFJumpFloodEDTTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::SDF_JUMP_FLOOD_EDT));
    detail::populate_logic_ui_entry<SDFMarchingCubesExtractTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::SDF_MARCHING_CUBES_EXTRACT));
    detail::populate_logic_ui_entry<SpatialVoronoiTerritoryControlTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::SPATIAL_VORONOI_TERRITORY_CONTROL));
    detail::populate_logic_ui_entry<TensorFieldEvaluateAndEigenTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::TENSOR_FIELD_EVALUATE_AND_EIGEN));
    detail::populate_logic_ui_entry<TensorHyperstreamlineNetworkTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::TENSOR_HYPERSTREAMLINE_NETWORK));
    detail::populate_logic_ui_entry<VoronoiDelaunayDualTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::VORONOI_DELAUNAY_DUAL));
    detail::populate_logic_ui_entry<SDFBytecodeEvalTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::SDF_BYTECODE_EVAL));
    detail::populate_logic_ui_entry<VectorTileDirtyEvalTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::VECTOR_TILE_DIRTY_EVAL));
    detail::populate_logic_ui_entry<SDFDeltaCompactTransformLogic<>>(r_out, static_cast<uint32_t>(GeometryTransformLogicId::SDF_DELTA_COMPACT));
}

void generate_geometry_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<PolygonBoundaryCullQueryLogic<>, true>(r_out, static_cast<uint32_t>(GeometryQueryLogicId::POLYGON_BOUNDARY_CULL));
    detail::populate_logic_ui_entry<TensorSingularityAndSeedQueryLogic<>, true>(r_out, static_cast<uint32_t>(GeometryQueryLogicId::TENSOR_SINGULARITY_AND_SEED));
}

void generate_geometry_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<SpatialHashPartitionMetadataLogic<>>(r_out, static_cast<uint32_t>(GeometryMetadataLogicId::SPATIAL_HASH_PARTITION));
    detail::populate_logic_ui_entry<VoronoiSeedRegionPartitionMetadataLogic<>>(r_out, static_cast<uint32_t>(GeometryMetadataLogicId::VORONOI_SEED_REGION_PARTITION));
}

[[nodiscard]] std::unique_ptr<INativeTask> create_geometry_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<GeometryTransformLogicId>(p_logic_id)) {
        case GeometryTransformLogicId::CONVEX_HULL_AND_OBB_FIT:           return detail::make_transform_task<ConvexHullAndOBBFitTransformLogic<>>();
        case GeometryTransformLogicId::CSG_CLIP_AND_SEAM_WELD:            return detail::make_transform_task<CSGClipAndSeamWeldTransformLogic<>>();
        case GeometryTransformLogicId::DELAUNAY_NAV_MESH_BUILD:           return detail::make_transform_task<DelaunayNavMeshBuildTransformLogic<>>();
        case GeometryTransformLogicId::POLYGON_TRIANGULATE_AND_OFFSET:    return detail::make_transform_task<PolygonTriangulateAndOffsetTransformLogic<>>();
        case GeometryTransformLogicId::SDF_FIELD_AND_CONTOUR:             return detail::make_transform_task<SDFFieldAndContourTransformLogic<>>();
        case GeometryTransformLogicId::SDF_JUMP_FLOOD_EDT:                return detail::make_transform_task<SDFJumpFloodEDTTransformLogic<>>();
        case GeometryTransformLogicId::SDF_MARCHING_CUBES_EXTRACT:        return detail::make_transform_task<SDFMarchingCubesExtractTransformLogic<>>();
        case GeometryTransformLogicId::SPATIAL_VORONOI_TERRITORY_CONTROL: return detail::make_transform_task<SpatialVoronoiTerritoryControlTransformLogic<>>();
        case GeometryTransformLogicId::TENSOR_FIELD_EVALUATE_AND_EIGEN:   return detail::make_transform_task<TensorFieldEvaluateAndEigenTransformLogic<>>();
        case GeometryTransformLogicId::TENSOR_HYPERSTREAMLINE_NETWORK:    return detail::make_transform_task<TensorHyperstreamlineNetworkTransformLogic<>>();
        case GeometryTransformLogicId::VORONOI_DELAUNAY_DUAL:             return detail::make_transform_task<VoronoiDelaunayDualTransformLogic<>>();
        case GeometryTransformLogicId::SDF_BYTECODE_EVAL:                 return detail::make_transform_task<SDFBytecodeEvalTransformLogic<>>();
        case GeometryTransformLogicId::VECTOR_TILE_DIRTY_EVAL:            return detail::make_transform_task<VectorTileDirtyEvalTransformLogic<>>();
        case GeometryTransformLogicId::SDF_DELTA_COMPACT:                 return detail::make_transform_task<SDFDeltaCompactTransformLogic<>>();
        default:                                                          return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_geometry_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<GeometryQueryLogicId>(p_logic_id)) {
        case GeometryQueryLogicId::POLYGON_BOUNDARY_CULL:       return detail::make_query_task<PolygonBoundaryCullQueryLogic<>>(p_op_id);
        case GeometryQueryLogicId::TENSOR_SINGULARITY_AND_SEED: return detail::make_query_task<TensorSingularityAndSeedQueryLogic<>>(p_op_id);
        default:                                                return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_geometry_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<GeometryMetadataLogicId>(p_logic_id)) {
        case GeometryMetadataLogicId::SPATIAL_HASH_PARTITION:        return detail::make_metadata_task<SpatialHashPartitionMetadataLogic<>>();
        case GeometryMetadataLogicId::VORONOI_SEED_REGION_PARTITION: return detail::make_metadata_task<VoronoiSeedRegionPartitionMetadataLogic<>>();
        default:                                                     return nullptr;
    }
}

} // namespace

void register_geometry_task_domain() {
    detail::register_spatial_task_domain(
        GEOMETRY_TASK_DOMAIN_NAME,
        "Geometry",
        GEOMETRY_TASK_MANIFEST_PATH,
        GEOMETRY_TASK_MANIFEST_VERSION,
        &generate_geometry_query_ui,
        &generate_geometry_transform_ui,
        &generate_geometry_metadata_ui,
        &create_geometry_transform_task,
        &create_geometry_query_task,
        &create_geometry_metadata_task
    );
}

void unregister_geometry_task_domain() {
    detail::unregister_spatial_task_domain(GEOMETRY_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
