#include "godot/minds/minds_task_registration.h"

#include "core/minds/metadata_logic/stimulus_latency_triage_metadata_logic.h"
#include "core/minds/mind_common.h"
#include "core/minds/query_logic/intuitive_leap_stochastic_query_logic.h"
#include "core/minds/query_logic/sensory_observation_wake_query_logic.h"
#include "core/minds/transform_logic/abductive_hypothesis_transform_logic.h"
#include "core/minds/transform_logic/contradiction_and_trust_reconcile_transform_logic.h"
#include "core/minds/transform_logic/deductive_syllogism_propagate_transform_logic.h"
#include "core/minds/transform_logic/deliberation_and_deception_transform_logic.h"
#include "core/minds/transform_logic/discourse_turn_and_prosody_transform_logic.h"
#include "core/minds/transform_logic/inductive_evidence_accumulate_transform_logic.h"
#include "core/minds/transform_logic/instinctive_affect_appraisal_transform_logic.h"
#include "core/minds/transform_logic/sememe_and_lexicon_morphology_transform_logic.h"
#include "core/minds/transform_logic/sensory_signal_decode_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_minds_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<IntuitiveLeapStochasticQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(MindsQueryLogicID::IntuitiveLeapStochastic)
    );
    detail::populate_logic_ui_entry<SensoryObservationWakeQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(MindsQueryLogicID::SensoryObservationWake)
    );
}

void generate_minds_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<AbductiveHypothesisTransformLogic<>>(
        r_out, static_cast<uint32_t>(MindsTransformLogicID::AbductiveHypothesis)
    );
    detail::populate_logic_ui_entry<ContradictionAndTrustReconcileTransformLogic<>>(
        r_out, static_cast<uint32_t>(MindsTransformLogicID::ContradictionAndTrustReconcile)
    );
    detail::populate_logic_ui_entry<DeductiveSyllogismPropagateTransformLogic<>>(
        r_out, static_cast<uint32_t>(MindsTransformLogicID::DeductiveSyllogismPropagate)
    );
    detail::populate_logic_ui_entry<DeliberationAndDeceptionTransformLogic<>>(
        r_out, static_cast<uint32_t>(MindsTransformLogicID::DeliberationAndDeception)
    );
    detail::populate_logic_ui_entry<DiscourseTurnAndProsodyTransformLogic<>>(
        r_out, static_cast<uint32_t>(MindsTransformLogicID::DiscourseTurnAndProsody)
    );
    detail::populate_logic_ui_entry<InductiveEvidenceAccumulateTransformLogic<>>(
        r_out, static_cast<uint32_t>(MindsTransformLogicID::InductiveEvidenceAccumulate)
    );
    detail::populate_logic_ui_entry<InstinctiveAffectAppraisalTransformLogic<>>(
        r_out, static_cast<uint32_t>(MindsTransformLogicID::InstinctiveAffectAppraisal)
    );
    detail::populate_logic_ui_entry<SememeAndLexiconMorphologyTransformLogic<>>(
        r_out, static_cast<uint32_t>(MindsTransformLogicID::SememeAndLexiconMorphology)
    );
    detail::populate_logic_ui_entry<SensorySignalDecodeTransformLogic<>>(
        r_out, static_cast<uint32_t>(MindsTransformLogicID::SensorySignalDecode)
    );
}

void generate_minds_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<StimulusLatencyTriageMetadataLogic<>>(
        r_out, static_cast<uint32_t>(MindsMetadataLogicID::StimulusLatencyTriage)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_minds_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<MindsTransformLogicID>(p_logic_id)) {
        case MindsTransformLogicID::AbductiveHypothesis:
            return detail::make_transform_task<AbductiveHypothesisTransformLogic<>>();
        case MindsTransformLogicID::ContradictionAndTrustReconcile:
            return detail::make_transform_task<ContradictionAndTrustReconcileTransformLogic<>>();
        case MindsTransformLogicID::DeductiveSyllogismPropagate:
            return detail::make_transform_task<DeductiveSyllogismPropagateTransformLogic<>>();
        case MindsTransformLogicID::DeliberationAndDeception:
            return detail::make_transform_task<DeliberationAndDeceptionTransformLogic<>>();
        case MindsTransformLogicID::DiscourseTurnAndProsody:
            return detail::make_transform_task<DiscourseTurnAndProsodyTransformLogic<>>();
        case MindsTransformLogicID::InductiveEvidenceAccumulate:
            return detail::make_transform_task<InductiveEvidenceAccumulateTransformLogic<>>();
        case MindsTransformLogicID::InstinctiveAffectAppraisal:
            return detail::make_transform_task<InstinctiveAffectAppraisalTransformLogic<>>();
        case MindsTransformLogicID::SememeAndLexiconMorphology:
            return detail::make_transform_task<SememeAndLexiconMorphologyTransformLogic<>>();
        case MindsTransformLogicID::SensorySignalDecode:
            return detail::make_transform_task<SensorySignalDecodeTransformLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_minds_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<MindsQueryLogicID>(p_logic_id)) {
        case MindsQueryLogicID::IntuitiveLeapStochastic:
            return detail::make_query_task<IntuitiveLeapStochasticQueryLogic<>>(p_op_id);
        case MindsQueryLogicID::SensoryObservationWake:
            return detail::make_query_task<SensoryObservationWakeQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_minds_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<MindsMetadataLogicID>(p_logic_id)) {
        case MindsMetadataLogicID::StimulusLatencyTriage:
            return detail::make_metadata_task<StimulusLatencyTriageMetadataLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_minds_task_domain() {
    detail::register_narrative_ai_task_domain(
        MINDS_TASK_DOMAIN_NAME,
        "Minds",
        MINDS_TASK_MANIFEST_PATH,
        MINDS_TASK_MANIFEST_VERSION,
        &generate_minds_query_ui,
        &generate_minds_transform_ui,
        &generate_minds_metadata_ui,
        &create_minds_transform_task,
        &create_minds_query_task,
        &create_minds_metadata_task
    );
}

void unregister_minds_task_domain() {
    detail::unregister_narrative_ai_task_domain(MINDS_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
