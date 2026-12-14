#pragma once

/**
 * @file noisy_channel_transceiver.h
 * @brief Pure C++26 Shannon-Weaver 6-Stage Noisy-Channel Transceiver, Sacks-Schegloff-Jefferson
 *        Turn-Allocation State Machine, and W3C SSML 1.1 Prosody/Phoneme Parser.
 *
 * Strictly isolated from `godot_cpp` so it compiles under `pure_core_env`.
 *
 * @note Thread-safety: All static methods are stateless and thread-safe when passed
 *       immutable `SemanticLexiconCore` references and disjoint output buffers.
 */

#include "export.h"
#include "core/communications/communications_common.h"
#include "core/linguistics/semantic_lexicon_core.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ideam::core {

/** @brief Full decoded utterance bundle returned by `NoisyChannelTransceiver::transmit_and_decode_utterance()`. */
struct DecodedUtteranceResult {
    SignalPacketPOD       packet{};
    EpistemicHandoffPOD   epistemic_handoff{};
    BeliefPod             synthesized_belief{};
    std::vector<uint16_t> transmitted_phoneme_masks;
    std::vector<uint16_t> degraded_phoneme_masks;
    std::vector<uint32_t> decoded_lexeme_ids;
    std::vector<uint32_t> decoded_sememe_ids;
    std::string           original_text;
    std::string           reconstructed_text;
};

/** @brief Parsed W3C SSML 1.1 utterance payload including prosody contour and PanPhon masks. */
struct SSMLParsedUtterance {
    std::string                   plain_text;
    std::string                   voice_name;
    int32_t                       gender            = 0;
    int32_t                       age               = 0;
    int32_t                       variant           = 0;
    std::vector<std::string>      desired_languages;
    int32_t                       volume            = 80;   ///< TTS volume `[0..100]`
    float                         pitch             = 1.0f; ///< TTS pitch `[0.0..2.0]`
    float                         rate              = 1.0f; ///< TTS rate `[0.1..10.0]`
    int32_t                       utterance_id      = 0;
    bool                          interrupt         = false;
    std::vector<ProsodySamplePOD> prosody_contour;          ///< `(Volume, Pitch)` control points for `Spline2DResource`
    std::vector<uint16_t>         phoneme_masks;            ///< Explicit `<phoneme>` + G2P 16-bit PanPhon masks
};

/**
 * @brief Stateless Shannon-Weaver noisy-channel encoder/degrader/decoder,
 *        Sacks-Schegloff-Jefferson turn-allocation engine, and SSML 1.1 parser/exporter.
 */
class IDEAM_NARRATIVE_AI_API NoisyChannelTransceiver {
public:
    NoisyChannelTransceiver() = default;
    ~NoisyChannelTransceiver() = default;

    // --- Stage 1: Encoder ---

    /**
     * @brief Encodes raw surface text into a contiguous 16-bit PanPhon articulatory feature stream.
     * @param p_text Input text.
     * @param p_lexicon Reference `SemanticLexiconCore`.
     * @param p_tx Transmitter state (elocution skill, dialect `active_lect_id`).
     * @param p_seed Deterministic seed for elocution slurring.
     * @param r_phoneme_masks Output flat phoneme mask stream.
     * @param r_word_phoneme_offsets Output CSR offsets per word.
     * @param r_word_phoneme_counts Output phoneme count per word.
     * @param r_source_words Output tokenized source words.
     */
    static void encode_text_to_phoneme_stream(
        std::string_view p_text,
        const SemanticLexiconCore &p_lexicon,
        const TransmitterStatePOD &p_tx,
        uint64_t p_seed,
        std::vector<uint16_t> &r_phoneme_masks,
        std::vector<uint32_t> &r_word_phoneme_offsets,
        std::vector<uint32_t> &r_word_phoneme_counts,
        std::vector<std::string> &r_source_words
    );

    // --- Stage 2: Transmitter & Medium ---

    /** @brief Computes effective signal-to-noise ratio (dB) across transmitter, medium, and receiver. */
    [[nodiscard]] static float compute_effective_snr_db(
        const TransmitterStatePOD &p_tx,
        const TransmissionMediumPOD &p_medium,
        const ReceiverStatePOD &p_rx,
        float p_prosody_volume_gain = 1.0f
    ) noexcept;

    /** @brief Maps an effective SNR (dB) value to its Miller-Nicely `NoiseVulnerabilityTier`. */
    [[nodiscard]] static NoiseVulnerabilityTier classify_noise_tier(
        float p_effective_snr_db
    ) noexcept;

    /** @brief Computes per-bit articulatory flip probability for a given SNR, sensitivity, and reverb penalty. */
    [[nodiscard]] static float compute_bit_flip_probability(
        float p_effective_snr_db,
        float p_tier_sensitivity,
        uint8_t p_reverb_penalty = 0
    ) noexcept;

    // --- Stage 3: Noise ---

    /**
     * @brief Applies hierarchical Place -> Manner -> Voicing/Vowel noise degradation in-place.
     * @return Count of completely erased/garbled syllables (saturated at 255).
     */
    static uint8_t degrade_phoneme_features_in_medium(
        const TransmissionMediumPOD &p_medium,
        float p_effective_snr_db,
        uint64_t p_random_seed,
        std::span<uint16_t> r_phoneme_feature_masks
    ) noexcept;

    // --- Stage 4: Receiver & Decoder ---

    /** @brief Decodes a noisy word phoneme slice against `p_lexicon`, returning best `LexemeID` or `0xFFFFFFFFu`. */
    [[nodiscard]] static uint32_t decode_word_phoneme_slice(
        std::span<const uint16_t> p_degraded_slice,
        const SemanticLexiconCore &p_lexicon,
        const ReceiverStatePOD &p_rx,
        uint16_t p_preferred_lect_id,
        float p_unintelligible_ceiling,
        float &r_best_distance,
        uint32_t &r_decoded_sememe_id
    ) noexcept;

    /** @brief Executes the full 6-stage encode -> medium -> noise -> decode -> epistemic handoff pipeline. */
    [[nodiscard]] static DecodedUtteranceResult transmit_and_decode_utterance(
        std::string_view p_raw_text,
        uint32_t p_source_fact_id,
        uint32_t p_intended_sememe_id,
        const TransmitterStatePOD &p_tx,
        const TransmissionMediumPOD &p_medium,
        const ReceiverStatePOD &p_rx,
        const SemanticLexiconCore &p_lexicon,
        uint64_t p_random_seed = 0x9E3779B97F4A7C15ULL,
        ProsodySamplePOD p_prosody = ProsodySamplePOD{}
    );

    // --- Sacks-Schegloff-Jefferson (1974) Discourse Turn Allocation State Machine ---

    /** @brief Evaluates Rules 1a/1b/1c and pragmatic interruption over `r_turn_state` and `r_participants`. */
    static DiscourseAllocationOutcome evaluate_discourse_turn_allocation(
        DiscourseTurnStatePOD &r_turn_state,
        std::span<DiscourseParticipantPOD> r_participants
    ) noexcept;

    // --- SSML 1.1 Parser & Exporter ---

    /** @brief Parses W3C SSML 1.1 markup into plain text, voice/TTS metadata, prosody contour, and PanPhon masks. */
    [[nodiscard]] static SSMLParsedUtterance parse_ssml_document(
        std::string_view p_ssml,
        const SemanticLexiconCore *p_optional_lexicon = nullptr
    );

    /** @brief Serializes an `SSMLParsedUtterance` back into a W3C SSML 1.1 `<speak>` document. */
    [[nodiscard]] static std::string export_to_ssml_document(
        const SSMLParsedUtterance &p_utterance
    );
};

} // namespace ideam::core
