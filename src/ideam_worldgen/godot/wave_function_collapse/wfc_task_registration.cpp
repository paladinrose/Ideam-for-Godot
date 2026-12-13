#include "godot/wave_function_collapse/wfc_task_registration.h"

#include "core/wave_function_collapse/metadata_logic/wfc_entropy_partition_metadata_logic.h"
#include "core/wave_function_collapse/query_logic/wfc_contradiction_detect_query_logic.h"
#include "core/wave_function_collapse/transform_logic/wfc_forward_collapse_and_propagate_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_wfc_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<WFCEntropyPartitionMetadataLogic<>>(
        r_out, static_cast<uint32_t>(WFCMetadataLogicId::WFC_ENTROPY_PARTITION)
    );
}

void generate_wfc_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<WFCContradictionDetectQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(WFCQueryLogicId::WFC_CONTRADICTION_DETECT)
    );
}

void generate_wfc_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<WFCForwardCollapseAndPropagateTransformLogic<>>(
        r_out, static_cast<uint32_t>(WFCTransformLogicId::WFC_FORWARD_COLLAPSE_AND_PROPAGATE)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_wfc_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<WFCMetadataLogicId>(p_logic_id)) {
        case WFCMetadataLogicId::WFC_ENTROPY_PARTITION:
            return detail::make_metadata_task<WFCEntropyPartitionMetadataLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_wfc_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<WFCQueryLogicId>(p_logic_id)) {
        case WFCQueryLogicId::WFC_CONTRADICTION_DETECT:
            return detail::make_query_task<WFCContradictionDetectQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_wfc_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<WFCTransformLogicId>(p_logic_id)) {
        case WFCTransformLogicId::WFC_FORWARD_COLLAPSE_AND_PROPAGATE:
            return detail::make_transform_task<WFCForwardCollapseAndPropagateTransformLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_wfc_task_domain() {
    detail::register_spatial_task_domain(
        WFC_TASK_DOMAIN_NAME,
        "WaveFunctionCollapse",
        WFC_TASK_MANIFEST_PATH,
        WFC_TASK_MANIFEST_VERSION,
        &generate_wfc_query_ui,
        &generate_wfc_transform_ui,
        &generate_wfc_metadata_ui,
        &create_wfc_transform_task,
        &create_wfc_query_task,
        &create_wfc_metadata_task
    );
}

void unregister_wfc_task_domain() {
    detail::unregister_spatial_task_domain(WFC_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
