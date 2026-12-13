#include "godot/procedural_generation/procedural_generation_task_registration.h"

#include "core/procedural_generation/metadata_logic/cascade_rule_compile_metadata_logic.h"
#include "core/procedural_generation/query_logic/reflection_selector_match_query_logic.h"
#include "core/procedural_generation/transform_logic/hierarchy_cardinality_propagate_transform_logic.h"
#include "core/procedural_generation/transform_logic/pattern_domain_initialize_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_procgen_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<CascadeRuleCompileMetadataLogic<>>(
        r_out, static_cast<uint32_t>(ProcGenMetadataLogicId::CASCADE_RULE_COMPILE)
    );
}

void generate_procgen_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ReflectionSelectorMatchQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(ProcGenQueryLogicId::REFLECTION_SELECTOR_MATCH)
    );
}

void generate_procgen_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<PatternDomainInitializeTransformLogic<>>(
        r_out, static_cast<uint32_t>(ProcGenTransformLogicId::PATTERN_DOMAIN_INITIALIZE)
    );
    detail::populate_logic_ui_entry<HierarchyCardinalityPropagateTransformLogic<>>(
        r_out, static_cast<uint32_t>(ProcGenTransformLogicId::HIERARCHY_CARDINALITY_PROPAGATE)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_procgen_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<ProcGenMetadataLogicId>(p_logic_id)) {
        case ProcGenMetadataLogicId::CASCADE_RULE_COMPILE:
            return detail::make_metadata_task<CascadeRuleCompileMetadataLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_procgen_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<ProcGenQueryLogicId>(p_logic_id)) {
        case ProcGenQueryLogicId::REFLECTION_SELECTOR_MATCH:
            return detail::make_query_task<ReflectionSelectorMatchQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_procgen_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<ProcGenTransformLogicId>(p_logic_id)) {
        case ProcGenTransformLogicId::PATTERN_DOMAIN_INITIALIZE:
            return detail::make_transform_task<PatternDomainInitializeTransformLogic<>>();
        case ProcGenTransformLogicId::HIERARCHY_CARDINALITY_PROPAGATE:
            return detail::make_transform_task<HierarchyCardinalityPropagateTransformLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_procedural_generation_task_domain() {
    detail::register_spatial_task_domain(
        PROCGEN_TASK_DOMAIN_NAME,
        "ProceduralGeneration",
        PROCGEN_TASK_MANIFEST_PATH,
        PROCGEN_TASK_MANIFEST_VERSION,
        &generate_procgen_query_ui,
        &generate_procgen_transform_ui,
        &generate_procgen_metadata_ui,
        &create_procgen_transform_task,
        &create_procgen_query_task,
        &create_procgen_metadata_task
    );
}

void unregister_procedural_generation_task_domain() {
    detail::unregister_spatial_task_domain(PROCGEN_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
