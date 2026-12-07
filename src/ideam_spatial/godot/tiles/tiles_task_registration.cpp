#include "godot/tiles/tiles_task_registration.h"

#include "core/tiles/metadata_logic/tiling_generation_and_hex_partition_metadata_logic.h"
#include "core/tiles/query_logic/tiling_lattice_cull_and_mask_query_logic.h"
#include "core/tiles/query_logic/tiling_piece_movement_rule_eval_query_logic.h"
#include "core/tiles/transform_logic/tiling_board_space_generate_transform_logic.h"
#include "core/tiles/transform_logic/tiling_boundary_clip_and_seam_stitch_transform_logic.h"
#include "core/tiles/transform_logic/tiling_dual_graph_wfc_transform_logic.h"
#include "core/tiles/transform_logic/tiling_hexize_and_border_extract_transform_logic.h"
#include "core/tiles/transform_logic/tiling_instance_transform_logic.h"
#include "core/tiles/transform_logic/tiling_quotient_astar_and_flow_field_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_tiles_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<TilingInstanceTransformLogic<>>(
        r_out, static_cast<uint32_t>(TilesTransformLogicId::INSTANCE)
    );
    detail::populate_logic_ui_entry<TilingBoundaryClipAndSeamStitchTransformLogic<>>(
        r_out, static_cast<uint32_t>(TilesTransformLogicId::BOUNDARY_CLIP_AND_SEAM_STITCH)
    );
    detail::populate_logic_ui_entry<TilingHexizeAndBorderExtractTransformLogic<>>(
        r_out, static_cast<uint32_t>(TilesTransformLogicId::HEXIZE_AND_BORDER_EXTRACT)
    );
    detail::populate_logic_ui_entry<TilingQuotientAStarAndFlowFieldTransformLogic<>>(
        r_out, static_cast<uint32_t>(TilesTransformLogicId::QUOTIENT_ASTAR_AND_FLOW_FIELD)
    );
    detail::populate_logic_ui_entry<TilingBoardSpaceGenerateTransformLogic<>>(
        r_out, static_cast<uint32_t>(TilesTransformLogicId::BOARD_SPACE_GENERATE)
    );
    detail::populate_logic_ui_entry<TilingDualGraphWFCTransformLogic<>>(
        r_out, static_cast<uint32_t>(TilesTransformLogicId::DUAL_GRAPH_WFC)
    );
}

void generate_tiles_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<TilingLatticeCullAndMaskQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(TilesQueryLogicId::LATTICE_CULL_AND_MASK)
    );
    detail::populate_logic_ui_entry<TilingPieceMovementRuleEvalQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(TilesQueryLogicId::PIECE_MOVEMENT_RULE_EVAL)
    );
}

void generate_tiles_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<TilingGenerationAndHexPartitionMetadataLogic<>>(
        r_out, static_cast<uint32_t>(TilesMetadataLogicId::GENERATION_AND_HEX_PARTITION)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_tiles_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<TilesTransformLogicId>(p_logic_id)) {
        case TilesTransformLogicId::INSTANCE:
            return detail::make_transform_task<TilingInstanceTransformLogic<>>();
        case TilesTransformLogicId::BOUNDARY_CLIP_AND_SEAM_STITCH:
            return detail::make_transform_task<TilingBoundaryClipAndSeamStitchTransformLogic<>>();
        case TilesTransformLogicId::HEXIZE_AND_BORDER_EXTRACT:
            return detail::make_transform_task<TilingHexizeAndBorderExtractTransformLogic<>>();
        case TilesTransformLogicId::QUOTIENT_ASTAR_AND_FLOW_FIELD:
            return detail::make_transform_task<TilingQuotientAStarAndFlowFieldTransformLogic<>>();
        case TilesTransformLogicId::BOARD_SPACE_GENERATE:
            return detail::make_transform_task<TilingBoardSpaceGenerateTransformLogic<>>();
        case TilesTransformLogicId::DUAL_GRAPH_WFC:
            return detail::make_transform_task<TilingDualGraphWFCTransformLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_tiles_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<TilesQueryLogicId>(p_logic_id)) {
        case TilesQueryLogicId::LATTICE_CULL_AND_MASK:
            return detail::make_query_task<TilingLatticeCullAndMaskQueryLogic<>>(p_op_id);
        case TilesQueryLogicId::PIECE_MOVEMENT_RULE_EVAL:
            return detail::make_query_task<TilingPieceMovementRuleEvalQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_tiles_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<TilesMetadataLogicId>(p_logic_id)) {
        case TilesMetadataLogicId::GENERATION_AND_HEX_PARTITION:
            return detail::make_metadata_task<TilingGenerationAndHexPartitionMetadataLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_tiles_task_domain() {
    detail::register_spatial_task_domain(
        TILES_TASK_DOMAIN_NAME,
        "Tiles",
        TILES_TASK_MANIFEST_PATH,
        TILES_TASK_MANIFEST_VERSION,
        &generate_tiles_query_ui,
        &generate_tiles_transform_ui,
        &generate_tiles_metadata_ui,
        &create_tiles_transform_task,
        &create_tiles_query_task,
        &create_tiles_metadata_task
    );
}

void unregister_tiles_task_domain() {
    detail::unregister_spatial_task_domain(TILES_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
