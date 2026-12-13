#include "godot/quantum_darwinism/quantum_darwinism_task_registration.h"

#include "core/quantum_darwinism/metadata_logic/conflict_horizon_box_partition_metadata_logic.h"
#include "core/quantum_darwinism/query_logic/pointer_state_einselection_query_logic.h"
#include "core/quantum_darwinism/transform_logic/channel_to_token_projection_transform_logic.h"
#include "core/quantum_darwinism/transform_logic/coherence_cascade_relax_and_propagate_transform_logic.h"
#include "core/quantum_darwinism/transform_logic/outward_wavefront_einselection_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_quantum_darwinism_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ConflictHorizonBoxPartitionMetadataLogic<>>(
        r_out, static_cast<uint32_t>(QuantumDarwinismMetadataLogicId::CONFLICT_HORIZON_BOX_PARTITION)
    );
}

void generate_quantum_darwinism_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<PointerStateEinselectionQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(QuantumDarwinismQueryLogicId::POINTER_STATE_EINSELECTION)
    );
}

void generate_quantum_darwinism_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<CoherenceCascadeRelaxAndPropagateTransformLogic<>>(
        r_out, static_cast<uint32_t>(QuantumDarwinismTransformLogicId::COHERENCE_CASCADE_RELAX_AND_PROPAGATE)
    );
    detail::populate_logic_ui_entry<OutwardWavefrontEinselectionTransformLogic<>>(
        r_out, static_cast<uint32_t>(QuantumDarwinismTransformLogicId::OUTWARD_WAVEFRONT_EINSELECTION)
    );
    detail::populate_logic_ui_entry<ChannelToTokenProjectionTransformLogic<>>(
        r_out, static_cast<uint32_t>(QuantumDarwinismTransformLogicId::CHANNEL_TO_TOKEN_PROJECTION)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_quantum_darwinism_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<QuantumDarwinismMetadataLogicId>(p_logic_id)) {
        case QuantumDarwinismMetadataLogicId::CONFLICT_HORIZON_BOX_PARTITION:
            return detail::make_metadata_task<ConflictHorizonBoxPartitionMetadataLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_quantum_darwinism_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<QuantumDarwinismQueryLogicId>(p_logic_id)) {
        case QuantumDarwinismQueryLogicId::POINTER_STATE_EINSELECTION:
            return detail::make_query_task<PointerStateEinselectionQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_quantum_darwinism_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<QuantumDarwinismTransformLogicId>(p_logic_id)) {
        case QuantumDarwinismTransformLogicId::COHERENCE_CASCADE_RELAX_AND_PROPAGATE:
            return detail::make_transform_task<CoherenceCascadeRelaxAndPropagateTransformLogic<>>();
        case QuantumDarwinismTransformLogicId::OUTWARD_WAVEFRONT_EINSELECTION:
            return detail::make_transform_task<OutwardWavefrontEinselectionTransformLogic<>>();
        case QuantumDarwinismTransformLogicId::CHANNEL_TO_TOKEN_PROJECTION:
            return detail::make_transform_task<ChannelToTokenProjectionTransformLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_quantum_darwinism_task_domain() {
    detail::register_spatial_task_domain(
        QUANTUM_DARWINISM_TASK_DOMAIN_NAME,
        "QuantumDarwinism",
        QUANTUM_DARWINISM_TASK_MANIFEST_PATH,
        QUANTUM_DARWINISM_TASK_MANIFEST_VERSION,
        &generate_quantum_darwinism_query_ui,
        &generate_quantum_darwinism_transform_ui,
        &generate_quantum_darwinism_metadata_ui,
        &create_quantum_darwinism_transform_task,
        &create_quantum_darwinism_query_task,
        &create_quantum_darwinism_metadata_task
    );
}

void unregister_quantum_darwinism_task_domain() {
    detail::unregister_spatial_task_domain(QUANTUM_DARWINISM_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
