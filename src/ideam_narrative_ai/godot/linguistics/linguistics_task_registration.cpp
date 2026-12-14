#include "godot/linguistics/linguistics_task_registration.h"

#include "core/linguistics/linguistics_common.h"
#include "core/linguistics/metadata_logic/lexicon_phoneme_feature_index_metadata_logic.h"
#include "core/linguistics/query_logic/matryoshka_binary_hamming_query_logic.h"
#include "core/linguistics/query_logic/seme_componential_affinity_query_logic.h"
#include "core/linguistics/transform_logic/bpe_subword_and_morphology_transform_logic.h"
#include "core/linguistics/transform_logic/phonetic_hamming_lexeme_decode_transform_logic.h"
#include "core/linguistics/transform_logic/semantic_frame_and_slm_mask_transform_logic.h"
#include "core/linguistics/transform_logic/wordnet_synset_hypernym_propagate_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_linguistics_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<SemeComponentialAffinityQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(LinguisticsQueryLogicID::SemeComponentialAffinity)
    );
    detail::populate_logic_ui_entry<MatryoshkaBinaryHammingQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(LinguisticsQueryLogicID::MatryoshkaBinaryHamming)
    );
}

void generate_linguistics_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<PhoneticHammingLexemeDecodeTransformLogic<>>(
        r_out, static_cast<uint32_t>(LinguisticsTransformLogicID::PhoneticHammingLexemeDecode)
    );
    detail::populate_logic_ui_entry<WordNetSynsetHypernymPropagateTransformLogic<>>(
        r_out, static_cast<uint32_t>(LinguisticsTransformLogicID::WordNetSynsetHypernymPropagate)
    );
    detail::populate_logic_ui_entry<BPESubwordAndMorphologyTransformLogic<>>(
        r_out, static_cast<uint32_t>(LinguisticsTransformLogicID::BPESubwordAndMorphology)
    );
    detail::populate_logic_ui_entry<SemanticFrameAndSLMMaskTransformLogic<>>(
        r_out, static_cast<uint32_t>(LinguisticsTransformLogicID::SemanticFrameAndSLMMask)
    );
}

void generate_linguistics_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<LexiconPhonemeFeatureIndexMetadataLogic<>>(
        r_out, static_cast<uint32_t>(LinguisticsMetadataLogicID::LexiconPhonemeFeatureIndex)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_linguistics_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<LinguisticsTransformLogicID>(p_logic_id)) {
        case LinguisticsTransformLogicID::PhoneticHammingLexemeDecode:
            return detail::make_transform_task<PhoneticHammingLexemeDecodeTransformLogic<uint32_t>>();
        case LinguisticsTransformLogicID::WordNetSynsetHypernymPropagate:
            return detail::make_transform_task<WordNetSynsetHypernymPropagateTransformLogic<uint32_t>>();
        case LinguisticsTransformLogicID::BPESubwordAndMorphology:
            return detail::make_transform_task<BPESubwordAndMorphologyTransformLogic<uint32_t>>();
        case LinguisticsTransformLogicID::SemanticFrameAndSLMMask:
            return detail::make_transform_task<SemanticFrameAndSLMMaskTransformLogic<uint32_t>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_linguistics_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<LinguisticsQueryLogicID>(p_logic_id)) {
        case LinguisticsQueryLogicID::SemeComponentialAffinity:
            return detail::make_query_task<SemeComponentialAffinityQueryLogic<float>>(p_op_id);
        case LinguisticsQueryLogicID::MatryoshkaBinaryHamming:
            return detail::make_query_task<MatryoshkaBinaryHammingQueryLogic<float>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_linguistics_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<LinguisticsMetadataLogicID>(p_logic_id)) {
        case LinguisticsMetadataLogicID::LexiconPhonemeFeatureIndex:
            return detail::make_metadata_task<LexiconPhonemeFeatureIndexMetadataLogic<uint32_t>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_linguistics_task_domain() {
    detail::register_narrative_ai_task_domain(
        LINGUISTICS_TASK_DOMAIN_NAME,
        "Linguistics",
        LINGUISTICS_TASK_MANIFEST_PATH,
        LINGUISTICS_TASK_MANIFEST_VERSION,
        &generate_linguistics_query_ui,
        &generate_linguistics_transform_ui,
        &generate_linguistics_metadata_ui,
        &create_linguistics_transform_task,
        &create_linguistics_query_task,
        &create_linguistics_metadata_task
    );
}

void unregister_linguistics_task_domain() {
    detail::unregister_narrative_ai_task_domain(LINGUISTICS_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
