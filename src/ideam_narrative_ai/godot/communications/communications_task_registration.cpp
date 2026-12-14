#include "godot/communications/communications_task_registration.h"

#include "core/communications/communications_common.h"
#include "core/communications/metadata_logic/discourse_turn_allocation_metadata_logic.h"
#include "core/communications/query_logic/channel_snr_audibility_query_logic.h"
#include "core/communications/transform_logic/noisy_medium_phoneme_degrade_transform_logic.h"
#include "core/communications/transform_logic/receiver_epistemic_handoff_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_communications_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ChannelSNRAudibilityQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(CommunicationsQueryLogicID::ChannelSNRAudibility)
    );
}

void generate_communications_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<NoisyMediumPhonemeDegradeTransformLogic<>>(
        r_out, static_cast<uint32_t>(CommunicationsTransformLogicID::NoisyMediumPhonemeDegrade)
    );
    detail::populate_logic_ui_entry<ReceiverEpistemicHandoffTransformLogic<>>(
        r_out, static_cast<uint32_t>(CommunicationsTransformLogicID::ReceiverEpistemicHandoff)
    );
}

void generate_communications_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<DiscourseTurnAllocationMetadataLogic<>>(
        r_out, static_cast<uint32_t>(CommunicationsMetadataLogicID::DiscourseTurnAllocation)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_communications_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<CommunicationsTransformLogicID>(p_logic_id)) {
        case CommunicationsTransformLogicID::NoisyMediumPhonemeDegrade:
            return detail::make_transform_task<NoisyMediumPhonemeDegradeTransformLogic<>>();
        case CommunicationsTransformLogicID::ReceiverEpistemicHandoff:
            return detail::make_transform_task<ReceiverEpistemicHandoffTransformLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_communications_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<CommunicationsQueryLogicID>(p_logic_id)) {
        case CommunicationsQueryLogicID::ChannelSNRAudibility:
            return detail::make_query_task<ChannelSNRAudibilityQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_communications_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<CommunicationsMetadataLogicID>(p_logic_id)) {
        case CommunicationsMetadataLogicID::DiscourseTurnAllocation:
            return detail::make_metadata_task<DiscourseTurnAllocationMetadataLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_communications_task_domain() {
    detail::register_narrative_ai_task_domain(
        COMMUNICATIONS_TASK_DOMAIN_NAME,
        "Communications",
        COMMUNICATIONS_TASK_MANIFEST_PATH,
        COMMUNICATIONS_TASK_MANIFEST_VERSION,
        &generate_communications_query_ui,
        &generate_communications_transform_ui,
        &generate_communications_metadata_ui,
        &create_communications_transform_task,
        &create_communications_query_task,
        &create_communications_metadata_task
    );
}

void unregister_communications_task_domain() {
    detail::unregister_narrative_ai_task_domain(COMMUNICATIONS_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
