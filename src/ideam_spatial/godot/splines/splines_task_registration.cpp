#include "godot/splines/splines_task_registration.h"

#include "core/splines/metadata_logic/spline_arc_length_lut_metadata_logic.h"
#include "core/splines/query_logic/spline_threshold_and_corridor_query_logic.h"
#include "core/splines/transform_logic/spline_1d_inverse_root_solve_transform_logic.h"
#include "core/splines/transform_logic/spline_4d_color_gradient_map_transform_logic.h"
#include "core/splines/transform_logic/spline_batch_evaluate_transform_logic.h"
#include "core/splines/transform_logic/spline_bishop_frame_sweep_transform_logic.h"
#include "core/splines/transform_logic/spline_closest_point_project_transform_logic.h"
#include "core/splines/transform_logic/spline_curvilinear_cage_deform_transform_logic.h"
#include "core/splines/transform_logic/spline_flatten_to_polyline_transform_logic.h"
#include "core/splines/transform_logic/spline_mesh_extrude_and_deform_transform_logic.h"
#include "core/splines/transform_logic/spline_physics_rope_bridge_transform_logic.h"
#include "core/splines/transform_logic/spline_vector_field_swirl_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_splines_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<Spline1DInverseRootSolveTransformLogic<>>(r_out, static_cast<uint32_t>(SplinesTransformLogicId::INVERSE_ROOT_SOLVE_1D));
    detail::populate_logic_ui_entry<Spline4DColorGradientMapTransformLogic<>>(r_out, static_cast<uint32_t>(SplinesTransformLogicId::COLOR_GRADIENT_MAP_4D));
    detail::populate_logic_ui_entry<SplineBatchEvaluateTransformLogic<>>(r_out, static_cast<uint32_t>(SplinesTransformLogicId::BATCH_EVALUATE));
    detail::populate_logic_ui_entry<SplineBishopFrameSweepTransformLogic<>>(r_out, static_cast<uint32_t>(SplinesTransformLogicId::BISHOP_FRAME_SWEEP));
    detail::populate_logic_ui_entry<SplineClosestPointProjectTransformLogic<>>(r_out, static_cast<uint32_t>(SplinesTransformLogicId::CLOSEST_POINT_PROJECT));
    detail::populate_logic_ui_entry<SplineCurvilinearCageDeformTransformLogic<>>(r_out, static_cast<uint32_t>(SplinesTransformLogicId::CURVILINEAR_CAGE_DEFORM));
    detail::populate_logic_ui_entry<SplineFlattenToPolylineTransformLogic<>>(r_out, static_cast<uint32_t>(SplinesTransformLogicId::FLATTEN_TO_POLYLINE));
    detail::populate_logic_ui_entry<SplineMeshExtrudeAndDeformTransformLogic<>>(r_out, static_cast<uint32_t>(SplinesTransformLogicId::MESH_EXTRUDE_AND_DEFORM));
    detail::populate_logic_ui_entry<SplinePhysicsRopeBridgeTransformLogic<>>(r_out, static_cast<uint32_t>(SplinesTransformLogicId::PHYSICS_ROPE_BRIDGE));
    detail::populate_logic_ui_entry<SplineVectorFieldSwirlTransformLogic<>>(r_out, static_cast<uint32_t>(SplinesTransformLogicId::VECTOR_FIELD_SWIRL));
}

void generate_splines_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<SplineThresholdAndCorridorQueryLogic<>, true>(
        r_out,
        static_cast<uint32_t>(SplinesQueryLogicId::THRESHOLD_AND_CORRIDOR)
    );
}

void generate_splines_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<SplineArcLengthLUTMetadataLogic<>>(
        r_out,
        static_cast<uint32_t>(SplinesMetadataLogicId::ARC_LENGTH_LUT)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_splines_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<SplinesTransformLogicId>(p_logic_id)) {
        case SplinesTransformLogicId::INVERSE_ROOT_SOLVE_1D:   return detail::make_transform_task<Spline1DInverseRootSolveTransformLogic<>>();
        case SplinesTransformLogicId::COLOR_GRADIENT_MAP_4D:   return detail::make_transform_task<Spline4DColorGradientMapTransformLogic<>>();
        case SplinesTransformLogicId::BATCH_EVALUATE:          return detail::make_transform_task<SplineBatchEvaluateTransformLogic<>>();
        case SplinesTransformLogicId::BISHOP_FRAME_SWEEP:      return detail::make_transform_task<SplineBishopFrameSweepTransformLogic<>>();
        case SplinesTransformLogicId::CLOSEST_POINT_PROJECT:   return detail::make_transform_task<SplineClosestPointProjectTransformLogic<>>();
        case SplinesTransformLogicId::CURVILINEAR_CAGE_DEFORM: return detail::make_transform_task<SplineCurvilinearCageDeformTransformLogic<>>();
        case SplinesTransformLogicId::FLATTEN_TO_POLYLINE:     return detail::make_transform_task<SplineFlattenToPolylineTransformLogic<>>();
        case SplinesTransformLogicId::MESH_EXTRUDE_AND_DEFORM: return detail::make_transform_task<SplineMeshExtrudeAndDeformTransformLogic<>>();
        case SplinesTransformLogicId::PHYSICS_ROPE_BRIDGE:     return detail::make_transform_task<SplinePhysicsRopeBridgeTransformLogic<>>();
        case SplinesTransformLogicId::VECTOR_FIELD_SWIRL:      return detail::make_transform_task<SplineVectorFieldSwirlTransformLogic<>>();
        default:                                               return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_splines_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<SplinesQueryLogicId>(p_logic_id)) {
        case SplinesQueryLogicId::THRESHOLD_AND_CORRIDOR:
            return detail::make_query_task<SplineThresholdAndCorridorQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_splines_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<SplinesMetadataLogicId>(p_logic_id)) {
        case SplinesMetadataLogicId::ARC_LENGTH_LUT:
            return detail::make_metadata_task<SplineArcLengthLUTMetadataLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_splines_task_domain() {
    detail::register_spatial_task_domain(
        SPLINES_TASK_DOMAIN_NAME,
        "Splines",
        SPLINES_TASK_MANIFEST_PATH,
        SPLINES_TASK_MANIFEST_VERSION,
        &generate_splines_query_ui,
        &generate_splines_transform_ui,
        &generate_splines_metadata_ui,
        &create_splines_transform_task,
        &create_splines_query_task,
        &create_splines_metadata_task
    );
}

void unregister_splines_task_domain() {
    detail::unregister_spatial_task_domain(SPLINES_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
