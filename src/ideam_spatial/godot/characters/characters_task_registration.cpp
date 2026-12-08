#include "godot/characters/characters_task_registration.h"

#include "core/characters/transform_logic/quad_loop_subdivision_and_lod_transform_logic.h"
#include "core/characters/transform_logic/sparse_morph_slider_evaluate_transform_logic.h"
#include "core/characters/transform_logic/surface_garment_refit_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_characters_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<QuadLoopSubdivisionAndLODTransformLogic<>>(
        r_out, static_cast<uint32_t>(CharactersTransformLogicId::QUAD_LOOP_SUBDIVISION_AND_LOD)
    );
    detail::populate_logic_ui_entry<SparseMorphSliderEvaluateTransformLogic<>>(
        r_out, static_cast<uint32_t>(CharactersTransformLogicId::SPARSE_MORPH_SLIDER_EVALUATE)
    );
    detail::populate_logic_ui_entry<SurfaceGarmentRefitTransformLogic<>>(
        r_out, static_cast<uint32_t>(CharactersTransformLogicId::SURFACE_GARMENT_REFIT)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_characters_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<CharactersTransformLogicId>(p_logic_id)) {
        case CharactersTransformLogicId::QUAD_LOOP_SUBDIVISION_AND_LOD:
            return detail::make_transform_task<QuadLoopSubdivisionAndLODTransformLogic<>>();
        case CharactersTransformLogicId::SPARSE_MORPH_SLIDER_EVALUATE:
            return detail::make_transform_task<SparseMorphSliderEvaluateTransformLogic<>>();
        case CharactersTransformLogicId::SURFACE_GARMENT_REFIT:
            return detail::make_transform_task<SurfaceGarmentRefitTransformLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_characters_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_op_id;
    (void)p_logic_id;
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;
    return nullptr;
}

[[nodiscard]] std::unique_ptr<INativeTask> create_characters_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_logic_id;
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;
    return nullptr;
}

} // namespace

void register_characters_task_domain() {
    detail::register_spatial_task_domain(
        CHARACTERS_TASK_DOMAIN_NAME,
        "Characters",
        CHARACTERS_TASK_MANIFEST_PATH,
        CHARACTERS_TASK_MANIFEST_VERSION,
        nullptr,
        &generate_characters_transform_ui,
        nullptr,
        &create_characters_transform_task,
        &create_characters_query_task,
        &create_characters_metadata_task
    );
}

void unregister_characters_task_domain() {
    detail::unregister_spatial_task_domain(CHARACTERS_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
