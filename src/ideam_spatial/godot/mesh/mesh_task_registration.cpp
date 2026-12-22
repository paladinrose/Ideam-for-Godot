#include "godot/mesh/mesh_task_registration.h"

#include "core/mesh/metadata_logic/geodesic_ring_metadata_logic.h"
#include "core/mesh/metadata_logic/lod_metadata_logic.h"
#include "core/mesh/metadata_logic/mesh_connected_islands_metadata_logic.h"
#include "core/mesh/query_logic/backface_and_silhouette_query_logic.h"
#include "core/mesh/query_logic/mesh_edge_strain_query_logic.h"
#include "core/mesh/query_logic/ray_triangle_intersect_query_logic.h"
#include "core/mesh/query_logic/swept_sphere_surface_query_logic.h"
#include "core/mesh/transform_logic/armor_spall_peel_transform_logic.h"
#include "core/mesh/transform_logic/bounds_extraction_transform_logic.h"
#include "core/mesh/transform_logic/edge_split_tear_transform_logic.h"
#include "core/mesh/transform_logic/face_center_and_area_transform_logic.h"
#include "core/mesh/transform_logic/impostor_angle_pack_transform_logic.h"
#include "core/mesh/transform_logic/mesh_attribute_region_commit_transform_logic.h"
#include "core/mesh/transform_logic/mesh_bounds_sync_transform_logic.h"
#include "core/mesh/transform_logic/mesh_hole_punch_boolean_transform_logic.h"
#include "core/mesh/transform_logic/mesh_laplacian_curvature_transform_logic.h"
#include "core/mesh/transform_logic/mesh_skin_region_commit_transform_logic.h"
#include "core/mesh/transform_logic/mesh_stream_pack_transform_logic.h"
#include "core/mesh/transform_logic/mesh_stream_unpack_transform_logic.h"
#include "core/mesh/transform_logic/mesh_surface_export_transform_logic.h"
#include "core/mesh/transform_logic/mesh_surface_import_transform_logic.h"
#include "core/mesh/transform_logic/mesh_surface_scatter_transform_logic.h"
#include "core/mesh/transform_logic/mesh_uv_projection_transform_logic.h"
#include "core/mesh/transform_logic/mesh_vertex_color_map_transform_logic.h"
#include "core/mesh/transform_logic/mesh_vertex_deform_transform_logic.h"
#include "core/mesh/transform_logic/mesh_vertex_region_commit_transform_logic.h"
#include "core/mesh/transform_logic/multi_mesh_buffer_sync_transform_logic.h"
#include "core/mesh/transform_logic/normal_recalc_transform_logic.h"
#include "core/mesh/transform_logic/planar_mesh_slice_transform_logic.h"
#include "core/mesh/transform_logic/quadric_mesh_decimate_transform_logic.h"
#include "core/mesh/transform_logic/tangent_recalc_transform_logic.h"
#include "core/mesh/transform_logic/voronoi_mesh_fracture_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

constexpr const char *MESH_DOMAIN_NAME   = "IdeamMesh";
constexpr const char *MESH_MENU_PREFIX   = "Mesh";
constexpr const char *MESH_MANIFEST_PATH = "res://addons/ideam/resources/mesh_task_manifest.tres";
constexpr int MESH_MANIFEST_VERSION      = 1;

void generate_mesh_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ArmorSpallPeelTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::ARMOR_SPALL_PEEL));
    detail::populate_logic_ui_entry<BoundsExtractionTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::BOUNDS_EXTRACTION));
    detail::populate_logic_ui_entry<EdgeSplitTearTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::EDGE_SPLIT_TEAR));
    detail::populate_logic_ui_entry<FaceCenterAndAreaTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::FACE_CENTER_AND_AREA));
    detail::populate_logic_ui_entry<MeshAttributeRegionCommitTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_ATTRIBUTE_REGION_COMMIT));
    detail::populate_logic_ui_entry<MeshBoundsSyncTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_BOUNDS_SYNC));
    detail::populate_logic_ui_entry<MeshHolePunchBooleanTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_HOLE_PUNCH_BOOLEAN));
    detail::populate_logic_ui_entry<MeshLaplacianCurvatureTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_LAPLACIAN_CURVATURE));
    detail::populate_logic_ui_entry<MeshSkinRegionCommitTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_SKIN_REGION_COMMIT));
    detail::populate_logic_ui_entry<MeshStreamPackTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_STREAM_PACK));
    detail::populate_logic_ui_entry<MeshStreamUnpackTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_STREAM_UNPACK));
    detail::populate_logic_ui_entry<MeshSurfaceExportTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_SURFACE_EXPORT));
    detail::populate_logic_ui_entry<MeshSurfaceImportTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_SURFACE_IMPORT));
    detail::populate_logic_ui_entry<MeshSurfaceScatterTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_SURFACE_SCATTER));
    detail::populate_logic_ui_entry<MeshUVProjectionTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_UV_PROJECTION));
    detail::populate_logic_ui_entry<MeshVertexColorMapTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_VERTEX_COLOR_MAP));
    detail::populate_logic_ui_entry<MeshVertexDeformTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_VERTEX_DEFORM));
    detail::populate_logic_ui_entry<MeshVertexRegionCommitTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MESH_VERTEX_REGION_COMMIT));
    detail::populate_logic_ui_entry<MultiMeshBufferSyncTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::MULTI_MESH_BUFFER_SYNC));
    detail::populate_logic_ui_entry<NormalRecalcTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::NORMAL_RECALC));
    detail::populate_logic_ui_entry<PlanarMeshSliceTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::PLANAR_MESH_SLICE));
    detail::populate_logic_ui_entry<QuadricMeshDecimateTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::QUADRIC_MESH_DECIMATE));
    detail::populate_logic_ui_entry<TangentRecalcTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::TANGENT_RECALC));
    detail::populate_logic_ui_entry<VoronoiMeshFractureTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::VORONOI_MESH_FRACTURE));
    detail::populate_logic_ui_entry<ImpostorAnglePackTransformLogic<>>(r_out, static_cast<uint32_t>(MeshTransformLogicId::IMPOSTOR_ANGLE_PACK));
}

void generate_mesh_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<BackfaceAndSilhouetteQueryLogic<>, true>(r_out, static_cast<uint32_t>(MeshQueryLogicId::BACKFACE_AND_SILHOUETTE));
    detail::populate_logic_ui_entry<MeshEdgeStrainQueryLogic<>, true>(r_out, static_cast<uint32_t>(MeshQueryLogicId::MESH_EDGE_STRAIN));
    detail::populate_logic_ui_entry<RayTriangleIntersectQueryLogic<>, true>(r_out, static_cast<uint32_t>(MeshQueryLogicId::RAY_TRIANGLE_INTERSECT));
    detail::populate_logic_ui_entry<SweptSphereSurfaceQueryLogic<>, true>(r_out, static_cast<uint32_t>(MeshQueryLogicId::SWEPT_SPHERE_SURFACE));
}

void generate_mesh_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<GeodesicRingMetadataLogic<>>(r_out, static_cast<uint32_t>(MeshMetadataLogicId::GEODESIC_RING));
    detail::populate_logic_ui_entry<LODMetadataLogic<>>(r_out, static_cast<uint32_t>(MeshMetadataLogicId::LOD_TIER));
    detail::populate_logic_ui_entry<MeshConnectedIslandsMetadataLogic<>>(r_out, static_cast<uint32_t>(MeshMetadataLogicId::MESH_CONNECTED_ISLANDS));
}

[[nodiscard]] std::unique_ptr<INativeTask> create_mesh_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<MeshTransformLogicId>(p_logic_id)) {
        case MeshTransformLogicId::ARMOR_SPALL_PEEL:             return detail::make_transform_task<ArmorSpallPeelTransformLogic<>>();
        case MeshTransformLogicId::BOUNDS_EXTRACTION:            return detail::make_transform_task<BoundsExtractionTransformLogic<>>();
        case MeshTransformLogicId::EDGE_SPLIT_TEAR:              return detail::make_transform_task<EdgeSplitTearTransformLogic<>>();
        case MeshTransformLogicId::FACE_CENTER_AND_AREA:         return detail::make_transform_task<FaceCenterAndAreaTransformLogic<>>();
        case MeshTransformLogicId::MESH_ATTRIBUTE_REGION_COMMIT: return detail::make_transform_task<MeshAttributeRegionCommitTransformLogic<>>();
        case MeshTransformLogicId::MESH_BOUNDS_SYNC:             return detail::make_transform_task<MeshBoundsSyncTransformLogic<>>();
        case MeshTransformLogicId::MESH_HOLE_PUNCH_BOOLEAN:      return detail::make_transform_task<MeshHolePunchBooleanTransformLogic<>>();
        case MeshTransformLogicId::MESH_LAPLACIAN_CURVATURE:     return detail::make_transform_task<MeshLaplacianCurvatureTransformLogic<>>();
        case MeshTransformLogicId::MESH_SKIN_REGION_COMMIT:      return detail::make_transform_task<MeshSkinRegionCommitTransformLogic<>>();
        case MeshTransformLogicId::MESH_STREAM_PACK:             return detail::make_transform_task<MeshStreamPackTransformLogic<>>();
        case MeshTransformLogicId::MESH_STREAM_UNPACK:           return detail::make_transform_task<MeshStreamUnpackTransformLogic<>>();
        case MeshTransformLogicId::MESH_SURFACE_EXPORT:          return detail::make_transform_task<MeshSurfaceExportTransformLogic<>>();
        case MeshTransformLogicId::MESH_SURFACE_IMPORT:          return detail::make_transform_task<MeshSurfaceImportTransformLogic<>>();
        case MeshTransformLogicId::MESH_SURFACE_SCATTER:         return detail::make_transform_task<MeshSurfaceScatterTransformLogic<>>();
        case MeshTransformLogicId::MESH_UV_PROJECTION:           return detail::make_transform_task<MeshUVProjectionTransformLogic<>>();
        case MeshTransformLogicId::MESH_VERTEX_COLOR_MAP:        return detail::make_transform_task<MeshVertexColorMapTransformLogic<>>();
        case MeshTransformLogicId::MESH_VERTEX_DEFORM:           return detail::make_transform_task<MeshVertexDeformTransformLogic<>>();
        case MeshTransformLogicId::MESH_VERTEX_REGION_COMMIT:    return detail::make_transform_task<MeshVertexRegionCommitTransformLogic<>>();
        case MeshTransformLogicId::MULTI_MESH_BUFFER_SYNC:       return detail::make_transform_task<MultiMeshBufferSyncTransformLogic<>>();
        case MeshTransformLogicId::NORMAL_RECALC:                return detail::make_transform_task<NormalRecalcTransformLogic<>>();
        case MeshTransformLogicId::PLANAR_MESH_SLICE:            return detail::make_transform_task<PlanarMeshSliceTransformLogic<>>();
        case MeshTransformLogicId::QUADRIC_MESH_DECIMATE:        return detail::make_transform_task<QuadricMeshDecimateTransformLogic<>>();
        case MeshTransformLogicId::TANGENT_RECALC:               return detail::make_transform_task<TangentRecalcTransformLogic<>>();
        case MeshTransformLogicId::VORONOI_MESH_FRACTURE:        return detail::make_transform_task<VoronoiMeshFractureTransformLogic<>>();
        case MeshTransformLogicId::IMPOSTOR_ANGLE_PACK:          return detail::make_transform_task<ImpostorAnglePackTransformLogic<>>();
        default:                                                 return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_mesh_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<MeshQueryLogicId>(p_logic_id)) {
        case MeshQueryLogicId::BACKFACE_AND_SILHOUETTE: return detail::make_query_task<BackfaceAndSilhouetteQueryLogic<>>(p_op_id);
        case MeshQueryLogicId::MESH_EDGE_STRAIN:        return detail::make_query_task<MeshEdgeStrainQueryLogic<>>(p_op_id);
        case MeshQueryLogicId::RAY_TRIANGLE_INTERSECT:  return detail::make_query_task<RayTriangleIntersectQueryLogic<>>(p_op_id);
        case MeshQueryLogicId::SWEPT_SPHERE_SURFACE:    return detail::make_query_task<SweptSphereSurfaceQueryLogic<>>(p_op_id);
        default:                                        return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_mesh_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<MeshMetadataLogicId>(p_logic_id)) {
        case MeshMetadataLogicId::GEODESIC_RING:          return detail::make_metadata_task<GeodesicRingMetadataLogic<>>();
        case MeshMetadataLogicId::LOD_TIER:               return detail::make_metadata_task<LODMetadataLogic<>>();
        case MeshMetadataLogicId::MESH_CONNECTED_ISLANDS: return detail::make_metadata_task<MeshConnectedIslandsMetadataLogic<>>();
        default:                                          return nullptr;
    }
}

} // namespace

void register_mesh_task_domain() {
    detail::register_spatial_task_domain(
        MESH_DOMAIN_NAME,
        MESH_MENU_PREFIX,
        MESH_MANIFEST_PATH,
        MESH_MANIFEST_VERSION,
        &generate_mesh_query_ui,
        &generate_mesh_transform_ui,
        &generate_mesh_metadata_ui,
        &create_mesh_transform_task,
        &create_mesh_query_task,
        &create_mesh_metadata_task
    );
}

void unregister_mesh_task_domain() {
    detail::unregister_spatial_task_domain(MESH_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
