#pragma once

/**
 * @file mind_common.h
 * @brief Pure C++26 POD types, epistemic reference-catalogue primitives, and compile-time
 *        deductive validity tables for `IdeamMinds`.
 *
 * Strictly isolated from `godot_cpp` so `core/minds/` compiles under `pure_core_env`.
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

// ============================================================================
// Domain Registry Constants & Compile-Time Task Logic Coordinates
// ============================================================================

inline constexpr const char *MINDS_TASK_DOMAIN_NAME   = "IdeamMinds";
inline constexpr const char *MINDS_TASK_MANIFEST_PATH = "res://addons/ideam_narrative_ai/resources/minds_task_manifest.tres";
inline constexpr int MINDS_TASK_MANIFEST_VERSION      = 2;

enum class MindsMetadataLogicID : uint32_t {
    StimulusLatencyTriage = 0,
    Count
};

enum class MindsQueryLogicID : uint32_t {
    IntuitiveLeapStochastic = 0,
    SensoryObservationWake,
    Count
};

enum class MindsTransformLogicID : uint32_t {
    AbductiveHypothesis = 0,
    ContradictionAndTrustReconcile,
    DeductiveSyllogismPropagate,
    DeliberationAndDeception,
    DiscourseTurnAndProsody,
    InductiveEvidenceAccumulate,
    InstinctiveAffectAppraisal,
    SememeAndLexiconMorphology,
    SensorySignalDecode,
    Count
};

// ============================================================================
// 1. Cognitive Wave Stages & Epistemic Fact Flags
// ============================================================================

enum class CognitiveWaveStage : uint8_t {
    WAVE_1_SENSORY_PERCEPTION          = 0, ///< Spatial/Event Ring -> wake observable fact_id bits
    WAVE_2_EMOTIONAL_APPRAISAL         = 1, ///< SIMD affect appraisal against instinctive traits
    WAVE_3_COGNITIVE_LATENCY_TRIAGE    = 2, ///< StimulusPriority (1..12), Abduction, Intuition & Induction
    WAVE_4_DELIBERATION_AND_DECEPTION  = 3, ///< Deductive syllogisms, truth/withhold/lie synthesis & Discourse
    WAVE_5_CONTRADICTION_REFLECTION    = 4  ///< Epistemic reconciliation, trust mutation & Sememe morphology
};

enum FactFlagBits : uint16_t {
    FACT_FLAG_NONE            = 0u,
    FACT_FLAG_PUBLIC          = 1u << 0, ///< Widely observable / common-sense baseline fact
    FACT_FLAG_SECRET          = 1u << 1, ///< Restricted / covert fact
    FACT_FLAG_ALIBI_RECORD    = 1u << 2, ///< Self-fact recorded when an agent emits a fabricated claim
    FACT_FLAG_CONTRADICTED    = 1u << 3, ///< Flagged during Wave 5 when a claim contradicts high-confidence belief
    FACT_FLAG_MISREFERENCED   = 1u << 4, ///< Catalogue entry points to `catalogued_fact_id != true_fact_id`
    FACT_FLAG_INTUITIVE_LEAP  = 1u << 5, ///< Woken via near-miss abductive intuition (`intuition_charge`)
    FACT_FLAG_DEDUCTIVE_CHAIN = 1u << 6, ///< Derived via valid categorical or transitive deduction
    FACT_FLAG_IMMUTABLE_RULE  = 1u << 7  ///< Invariant law/rule of a `GameBoard` or physical tome
};

/**
 * @brief Built-in Akashic Tome domains (`uint16_t` supports up to 65,535 truth domains).
 */
enum AkashicTomeDomain : uint16_t {
    TOME_PHYSICAL_REALITY    = 0u,
    TOME_GAME_BOARD_RULES    = 1u,
    TOME_FACTION_OR_CULTURE  = 2u,
    TOME_SIMULATION_OR_DREAM = 3u,
    TOME_USER_CUSTOM_START   = 16u
};

/**
 * @brief Packed 64-bit composite key uniquely identifying a fact across Akashic Tomes.
 */
struct alignas(8) AkashicFactKey {
    uint32_t fact_id = 0u;
    uint16_t tome_id = static_cast<uint16_t>(TOME_PHYSICAL_REALITY);
    uint16_t flags   = 0u;

    [[nodiscard]] constexpr uint64_t packed() const noexcept {
        return (static_cast<uint64_t>(tome_id) << 32u) | static_cast<uint64_t>(fact_id);
    }

    [[nodiscard]] constexpr bool operator==(const AkashicFactKey &p_other) const noexcept {
        return fact_id == p_other.fact_id && tome_id == p_other.tome_id;
    }
};
static_assert(sizeof(AkashicFactKey) == 8, "AkashicFactKey must be 8 bytes.");
static_assert(std::is_trivially_copyable_v<AkashicFactKey>, "AkashicFactKey must be trivially copyable.");

/**
 * @brief 16-byte metadata descriptor for an individual Akashic Tome source.
 */
struct alignas(8) AkashicTomeHeaderPod {
    uint16_t tome_id           = static_cast<uint16_t>(TOME_PHYSICAL_REALITY);
    uint16_t domain_flags      = 0u;
    uint32_t fact_slice_offset = 0u;
    uint32_t fact_slice_count  = 0u;
    float    authority_weight  = 1.0f;
};
static_assert(sizeof(AkashicTomeHeaderPod) == 16, "AkashicTomeHeaderPod must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<AkashicTomeHeaderPod>, "AkashicTomeHeaderPod must be trivially copyable.");

// ============================================================================
// 2. Objective Ground Truth (`FactPod`, 32B) & Subjective Catalogue (`BeliefPod`, 32B)
// ============================================================================

/**
 * @brief Compact 32-byte objective ground-truth fact record stored inside an Akashic Tome.
 */
struct alignas(8) FactPod {
    uint32_t fact_id       = 0u;
    uint32_t subject_id    = 0u;
    int64_t  truth_value   = 0;
    uint32_t location_id   = 0u;
    float    timestamp     = 0.0f;
    float    base_salience = 1.0f;
    uint16_t predicate_id  = 0u;
    uint16_t flags         = FACT_FLAG_NONE;

    [[nodiscard]] constexpr uint16_t get_tome_id() const noexcept {
        return static_cast<uint16_t>((flags >> 8u) & 0x00FFu);
    }

    constexpr void set_tome_id(uint16_t p_tome_id) noexcept {
        flags = static_cast<uint16_t>((flags & 0x00FFu) | ((p_tome_id & 0x00FFu) << 8u));
    }

    [[nodiscard]] constexpr uint16_t get_flag_bits() const noexcept {
        return static_cast<uint16_t>(flags & 0x00FFu);
    }

    constexpr void set_flag_bits(uint16_t p_flag_bits) noexcept {
        flags = static_cast<uint16_t>((flags & 0xFF00u) | (p_flag_bits & 0x00FFu));
    }

    [[nodiscard]] constexpr bool is_sound(int64_t p_sememe_or_value) const noexcept {
        return truth_value == p_sememe_or_value;
    }
};
static_assert(sizeof(FactPod) == 32, "FactPod must remain exactly 32 bytes.");
static_assert(std::is_trivially_copyable_v<FactPod>, "FactPod must be trivially copyable.");

/**
 * @brief Compact 32-byte subjective per-agent reference catalogue belief record.
 */
struct alignas(8) BeliefPod {
    uint32_t fact_id          = 0u;
    uint32_t source_agent_id  = 0u;
    int64_t  believed_value   = 0;
    float    confidence       = 1.0f;
    float    acceptance       = 0.0f;
    float    emotional_charge = 0.0f;
    float    intuition_charge = 0.0f;

    [[nodiscard]] constexpr bool is_knowledge(
        int64_t p_ground_truth,
        float p_knowledge_threshold = 1.0f
    ) const noexcept {
        return (believed_value == p_ground_truth) &&
               ((confidence + acceptance) >= p_knowledge_threshold);
    }

    [[nodiscard]] constexpr bool is_knowledge(
        const FactPod &p_true_fact,
        uint32_t p_true_fact_id,
        float p_knowledge_threshold = 1.0f
    ) const noexcept {
        return (fact_id == p_true_fact_id) &&
               (believed_value == p_true_fact.truth_value) &&
               ((confidence + acceptance) >= p_knowledge_threshold);
    }

    constexpr void apply_inductive_evidence(float p_evidence_strength, float p_cogence_weight = 1.0f) noexcept {
        const float delta = std::clamp(p_evidence_strength * p_cogence_weight, -1.0f, 1.0f);
        if (delta >= 0.0f) {
            confidence = std::clamp(confidence + (1.0f - confidence) * delta, 0.0f, 1.0f);
        } else {
            confidence = std::clamp(confidence * (1.0f + delta), 0.0f, 1.0f);
        }
    }

    constexpr bool apply_abductive_observation(
        float p_clarity,
        float p_hypothesis_consistency,
        float p_acceptance_floor = 0.5f,
        float p_intuition_margin = 0.25f
    ) noexcept {
        const float score = std::clamp(p_clarity * p_hypothesis_consistency, 0.0f, 1.0f);
        if (score >= p_acceptance_floor) {
            acceptance = std::clamp(std::max(acceptance, score), 0.0f, 1.0f);
            return true;
        }
        if (score + p_intuition_margin >= p_acceptance_floor) {
            const float proximity = 1.0f - ((p_acceptance_floor - score) / std::max(0.0001f, p_intuition_margin));
            intuition_charge = std::clamp(intuition_charge + 0.25f * proximity, 0.0f, 1.0f);
        }
        return false;
    }
};
static_assert(sizeof(BeliefPod) == 32, "BeliefPod must remain exactly 32 bytes.");
static_assert(std::is_trivially_copyable_v<BeliefPod>, "BeliefPod must be trivially copyable.");

/**
 * @brief 16-byte companion reference-routing header tracking multi-tome provenance and misreferencing.
 */
struct alignas(8) BeliefCatalogueEntryPod {
    uint32_t catalogued_fact_id = 0u;
    uint32_t true_fact_id       = 0u;
    uint16_t believed_tome_id   = static_cast<uint16_t>(TOME_PHYSICAL_REALITY);
    uint16_t true_tome_id       = static_cast<uint16_t>(TOME_PHYSICAL_REALITY);
    uint8_t  stimulus_priority  = 1u;
    uint8_t  catalogue_flags    = 0u;
    uint16_t sememe_id          = 0u;

    [[nodiscard]] constexpr bool is_misreferenced() const noexcept {
        return (catalogued_fact_id != true_fact_id) || (believed_tome_id != true_tome_id);
    }
};
static_assert(sizeof(BeliefCatalogueEntryPod) == 16, "BeliefCatalogueEntryPod must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<BeliefCatalogueEntryPod>, "BeliefCatalogueEntryPod must be trivially copyable.");

// ============================================================================
// 3. Deductive Reasoning: `LogicalQuantifier`, `SyllogisticFigure` & 256-Bit LUT
// ============================================================================

enum class LogicalQuantifier : uint8_t {
    ALL      = 0u,
    NONE     = 1u,
    SOME     = 2u,
    NOT_SOME = 3u
};

enum class SyllogisticFigure : uint8_t {
    MP_SM = 0u,
    PM_SM = 1u,
    MP_MS = 2u,
    PM_MS = 3u
};

[[nodiscard]] constexpr uint8_t pack_syllogistic_form(
    SyllogisticFigure p_figure,
    LogicalQuantifier p_major_q,
    LogicalQuantifier p_minor_q,
    LogicalQuantifier p_conclusion_q
) noexcept {
    return static_cast<uint8_t>(
        ((static_cast<uint8_t>(p_figure) & 0x03u) << 6u) |
        ((static_cast<uint8_t>(p_major_q) & 0x03u) << 4u) |
        ((static_cast<uint8_t>(p_minor_q) & 0x03u) << 2u) |
        (static_cast<uint8_t>(p_conclusion_q) & 0x03u)
    );
}

[[nodiscard]] consteval bool evaluate_syllogism_validity_reference(
    SyllogisticFigure p_figure,
    LogicalQuantifier p_major,
    LogicalQuantifier p_minor,
    LogicalQuantifier p_conclusion
) noexcept {
    switch (p_figure) {
        case SyllogisticFigure::MP_SM:
            if (p_major == LogicalQuantifier::ALL) {
                if (p_minor == LogicalQuantifier::ALL) {
                    if (p_conclusion == LogicalQuantifier::ALL ||
                        p_conclusion == LogicalQuantifier::SOME) {
                        return true;
                    }
                }
                if (p_minor == LogicalQuantifier::SOME &&
                    p_conclusion == LogicalQuantifier::SOME) {
                    return true;
                }
            } else if (p_major == LogicalQuantifier::NONE) {
                if (p_minor == LogicalQuantifier::ALL) {
                    if (p_conclusion == LogicalQuantifier::NONE ||
                        p_conclusion == LogicalQuantifier::NOT_SOME) {
                        return true;
                    }
                } else if (p_minor == LogicalQuantifier::SOME &&
                           p_conclusion == LogicalQuantifier::NOT_SOME) {
                    return true;
                }
            }
            break;

        case SyllogisticFigure::PM_SM:
            if (p_major == LogicalQuantifier::ALL) {
                if (p_minor == LogicalQuantifier::NONE) {
                    if (p_conclusion == LogicalQuantifier::NONE ||
                        p_conclusion == LogicalQuantifier::NOT_SOME) {
                        return true;
                    }
                } else if (p_minor == LogicalQuantifier::NOT_SOME &&
                           p_conclusion == LogicalQuantifier::NOT_SOME) {
                    return true;
                }
            } else if (p_major == LogicalQuantifier::NONE) {
                if (p_minor == LogicalQuantifier::ALL) {
                    if (p_conclusion == LogicalQuantifier::NONE ||
                        p_conclusion == LogicalQuantifier::NOT_SOME) {
                        return true;
                    }
                } else if (p_minor == LogicalQuantifier::SOME &&
                           p_conclusion == LogicalQuantifier::NOT_SOME) {
                    return true;
                }
            }
            break;

        case SyllogisticFigure::MP_MS:
            if (p_major == LogicalQuantifier::ALL) {
                if (p_conclusion == LogicalQuantifier::SOME) {
                    if (p_minor == LogicalQuantifier::ALL ||
                        p_minor == LogicalQuantifier::SOME) {
                        return true;
                    }
                }
            } else if (p_major == LogicalQuantifier::NONE) {
                if (p_conclusion == LogicalQuantifier::NOT_SOME) {
                    if (p_minor == LogicalQuantifier::ALL ||
                        p_minor == LogicalQuantifier::SOME) {
                        return true;
                    }
                }
            } else if (p_major == LogicalQuantifier::SOME &&
                       p_minor == LogicalQuantifier::ALL &&
                       p_conclusion == LogicalQuantifier::SOME) {
                return true;
            } else if (p_major == LogicalQuantifier::NOT_SOME &&
                       p_minor == LogicalQuantifier::ALL &&
                       p_conclusion == LogicalQuantifier::NOT_SOME) {
                return true;
            }
            break;

        case SyllogisticFigure::PM_MS:
            if (p_major == LogicalQuantifier::ALL) {
                if (p_minor == LogicalQuantifier::NONE) {
                    if (p_conclusion == LogicalQuantifier::NONE ||
                        p_conclusion == LogicalQuantifier::NOT_SOME) {
                        return true;
                    }
                } else if (p_minor == LogicalQuantifier::ALL &&
                           p_conclusion == LogicalQuantifier::SOME) {
                    return true;
                }
            } else if (p_major == LogicalQuantifier::NONE) {
                if (p_conclusion == LogicalQuantifier::NOT_SOME) {
                    if (p_minor == LogicalQuantifier::SOME ||
                        p_minor == LogicalQuantifier::ALL) {
                        return true;
                    }
                }
            } else if (p_major == LogicalQuantifier::SOME &&
                       p_minor == LogicalQuantifier::ALL &&
                       p_conclusion == LogicalQuantifier::SOME) {
                return true;
            }
            break;
    }
    return false;
}

inline constexpr std::array<uint64_t, 4> SYLLOGISM_VALIDITY_LUT = []() consteval {
    std::array<uint64_t, 4> lut{0ULL, 0ULL, 0ULL, 0ULL};
    for (uint32_t idx = 0; idx < 256u; ++idx) {
        const auto fig   = static_cast<SyllogisticFigure>((idx >> 6u) & 0x03u);
        const auto major = static_cast<LogicalQuantifier>((idx >> 4u) & 0x03u);
        const auto minor = static_cast<LogicalQuantifier>((idx >> 2u) & 0x03u);
        const auto concl = static_cast<LogicalQuantifier>(idx & 0x03u);
        if (evaluate_syllogism_validity_reference(fig, major, minor, concl)) {
            lut[idx >> 6u] |= (1ULL << (idx & 63u));
        }
    }
    return lut;
}();

[[nodiscard]] constexpr bool is_syllogism_valid(uint8_t p_packed_index) noexcept {
    return (SYLLOGISM_VALIDITY_LUT[p_packed_index >> 6u] & (1ULL << (p_packed_index & 63u))) != 0ULL;
}

[[nodiscard]] constexpr bool is_syllogism_valid(
    SyllogisticFigure p_figure,
    LogicalQuantifier p_major_q,
    LogicalQuantifier p_minor_q,
    LogicalQuantifier p_conclusion_q
) noexcept {
    return is_syllogism_valid(pack_syllogistic_form(p_figure, p_major_q, p_minor_q, p_conclusion_q));
}

static_assert(is_syllogism_valid(SyllogisticFigure::MP_SM, LogicalQuantifier::ALL, LogicalQuantifier::ALL, LogicalQuantifier::ALL), "Barbara (AAA-1) must be valid.");
static_assert(is_syllogism_valid(SyllogisticFigure::MP_SM, LogicalQuantifier::NONE, LogicalQuantifier::ALL, LogicalQuantifier::NONE), "Celarent (EAE-1) must be valid.");
static_assert(!is_syllogism_valid(SyllogisticFigure::MP_SM, LogicalQuantifier::SOME, LogicalQuantifier::SOME, LogicalQuantifier::SOME), "Two particular premises (III-1) must be invalid.");

// ============================================================================
// 4. `StimulusPriority` 12-Tier Latency Triage Lattice
// ============================================================================

enum class StimulusPriority : uint8_t {
    NONE                     = 0u,
    OLD_NEUTRAL_UNCHANGED    = 1u,
    OLD_BENEFICIAL_UNCHANGED = 2u,
    OLD_UNKNOWN_UNCHANGED    = 3u,

    OLD_NEUTRAL_CHANGED      = 4u,
    OLD_BENEFICIAL_CHANGED   = 5u,

    NEW_NEUTRAL              = 6u,
    NEW_BENEFICIAL           = 7u,

    OLD_THREAT_UNCHANGED     = 8u,
    OLD_UNKNOWN_CHANGED      = 9u,
    OLD_THREAT_CHANGED       = 10u,

    NEW_UNKNOWN              = 11u,
    NEW_THREAT               = 12u
};

enum class StimulusValence : uint8_t {
    NEUTRAL    = 0u,
    BENEFICIAL = 1u,
    UNKNOWN    = 2u,
    THREAT     = 3u
};

[[nodiscard]] constexpr StimulusPriority classify_stimulus_priority(
    bool p_is_new,
    bool p_has_changed,
    StimulusValence p_valence
) noexcept {
    if (p_is_new) {
        switch (p_valence) {
            case StimulusValence::NEUTRAL:    return StimulusPriority::NEW_NEUTRAL;
            case StimulusValence::BENEFICIAL: return StimulusPriority::NEW_BENEFICIAL;
            case StimulusValence::UNKNOWN:    return StimulusPriority::NEW_UNKNOWN;
            case StimulusValence::THREAT:     return StimulusPriority::NEW_THREAT;
        }
    } else if (p_has_changed) {
        switch (p_valence) {
            case StimulusValence::NEUTRAL:    return StimulusPriority::OLD_NEUTRAL_CHANGED;
            case StimulusValence::BENEFICIAL: return StimulusPriority::OLD_BENEFICIAL_CHANGED;
            case StimulusValence::UNKNOWN:    return StimulusPriority::OLD_UNKNOWN_CHANGED;
            case StimulusValence::THREAT:     return StimulusPriority::OLD_THREAT_CHANGED;
        }
    } else {
        switch (p_valence) {
            case StimulusValence::NEUTRAL:    return StimulusPriority::OLD_NEUTRAL_UNCHANGED;
            case StimulusValence::BENEFICIAL: return StimulusPriority::OLD_BENEFICIAL_UNCHANGED;
            case StimulusValence::UNKNOWN:    return StimulusPriority::OLD_UNKNOWN_UNCHANGED;
            case StimulusValence::THREAT:     return StimulusPriority::OLD_THREAT_UNCHANGED;
        }
    }
    return StimulusPriority::OLD_NEUTRAL_UNCHANGED;
}

// ============================================================================
// 5. Sensory Perception, Abduction, Induction, Explanation & Discourse PODs
// ============================================================================

enum class SensoryModality : uint8_t {
    SIGHT         = 0u,
    HEARING       = 1u,
    TOUCH         = 2u,
    INTEROCEPTION = 3u
};

struct alignas(8) SensoryEventPod {
    uint32_t sensor_agent_id     = 0u;
    uint32_t target_fact_id      = 0u;
    int64_t  sensed_value        = 0;
    float    raw_clarity         = 1.0f;
    float    environmental_noise = 0.0f;
    uint32_t perceived_fact_id   = 0u;
    uint16_t tome_id             = static_cast<uint16_t>(TOME_PHYSICAL_REALITY);
    SensoryModality modality     = SensoryModality::SIGHT;
    uint8_t  flags               = 0u;

    [[nodiscard]] constexpr float effective_clarity() const noexcept {
        return std::clamp(raw_clarity * (1.0f - std::clamp(environmental_noise, 0.0f, 1.0f)), 0.0f, 1.0f);
    }

    [[nodiscard]] constexpr uint32_t resolved_catalogued_fact_id() const noexcept {
        return (perceived_fact_id != 0u) ? perceived_fact_id : target_fact_id;
    }
};
static_assert(sizeof(SensoryEventPod) == 32, "SensoryEventPod must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<SensoryEventPod>, "SensoryEventPod must be trivially copyable.");

struct alignas(8) ObservationPod {
    uint32_t fact_id         = 0u;
    uint32_t sememe_id       = 0u;
    float    clarity         = 1.0f;
    uint16_t tome_id         = static_cast<uint16_t>(TOME_PHYSICAL_REALITY);
    SensoryModality modality = SensoryModality::SIGHT;
    uint8_t  priority        = static_cast<uint8_t>(StimulusPriority::NEW_NEUTRAL);
};
static_assert(sizeof(ObservationPod) == 16, "ObservationPod must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<ObservationPod>, "ObservationPod must be trivially copyable.");

struct alignas(8) HypothesisPod {
    uint32_t hypothesis_fact_id        = 0u;
    uint32_t theory_group_id           = 0u;
    uint32_t required_observation_mask = 0u;
    float    consistency_score         = 1.0f;
};
static_assert(sizeof(HypothesisPod) == 16, "HypothesisPod must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<HypothesisPod>, "HypothesisPod must be trivially copyable.");

struct alignas(8) EvidencePod {
    uint32_t target_fact_id = 0u;
    uint32_t sample_count   = 0u;
    float    strength       = 0.0f;
    float    cogence        = 1.0f;
};
static_assert(sizeof(EvidencePod) == 16, "EvidencePod must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<EvidencePod>, "EvidencePod must be trivially copyable.");

struct alignas(8) SyllogisticPropositionPod {
    uint32_t major_premise_fact_id = 0u;
    uint32_t minor_premise_fact_id = 0u;
    uint32_t conclusion_fact_id    = 0u;
    uint8_t  packed_syllogism_form = 0u;
    uint8_t  is_transitive         = 0u;
    uint16_t tome_id               = static_cast<uint16_t>(TOME_PHYSICAL_REALITY);

    [[nodiscard]] constexpr bool is_valid_deduction() const noexcept {
        return (is_transitive != 0u) ? true : is_syllogism_valid(packed_syllogism_form);
    }
};
static_assert(sizeof(SyllogisticPropositionPod) == 16, "SyllogisticPropositionPod must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<SyllogisticPropositionPod>, "SyllogisticPropositionPod must be trivially copyable.");

struct alignas(8) ExplanationPod {
    uint32_t fact_slice_offset       = 0u;
    uint16_t fact_slice_count        = 0u;
    uint16_t cause_slice_count       = 0u;
    uint32_t cause_slice_offset      = 0u;
    uint16_t consequence_slice_count = 0u;
    uint16_t owner_agent_id          = 0u;
};
static_assert(sizeof(ExplanationPod) == 16, "ExplanationPod must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<ExplanationPod>, "ExplanationPod must be trivially copyable.");

// ============================================================================
// 6. Spoken Dialogue, Prosody & Sememe Morphology
// ============================================================================

enum class TurnConstructionUnitType : uint8_t {
    UNDEFINED  = 0u,
    LEXICAL    = 1u,
    PHRASAL    = 2u,
    CLAUSAL    = 3u,
    SENTENTIAL = 4u
};

enum class TurnResolutionType : uint8_t {
    UNRESOLVED   = 0u,
    INTONATIONAL = 1u,
    GRAMMATICAL  = 2u,
    PRAGMATICAL  = 3u
};

enum class DiscourseTransitionType : uint8_t {
    UNDEFINED   = 0u,
    GRAMMATICAL = 1u,
    PROSODIC    = 2u,
    PRAGMATIC   = 3u,
    NON_VERBAL  = 4u
};

enum class TurnAllocationRule : uint8_t {
    SPEAKER_SELECTS_NEXT = 0u,
    SELF_SELECT_FIRST    = 1u,
    SPEAKER_CONTINUES    = 2u
};

enum class SememicForm : uint8_t {
    NOT_SET                = 0u,
    UNKNOWN                = 1u,
    PRIMARY_DENOTATION     = 2u,
    SECONDARY_DENOTATION   = 3u,
    ANALOGOUS_CONNOTATION  = 4u,
    EMOTIVE_CONNOTATION    = 5u,
    EVALUATIVE_CONNOTATION = 6u
};

struct alignas(8) DiscourseTurnPod {
    uint32_t discourse_id              = 0u;
    uint32_t active_speaker_id         = 0u;
    uint32_t selected_next_id          = 0u;
    uint32_t prosody_spline_2d_id      = 0u;
    float    percent_transmitted       = 0.0f;
    float    current_volume            = 1.0f;
    float    current_pitch             = 1.0f;
    TurnConstructionUnitType tcu_type  = TurnConstructionUnitType::SENTENTIAL;
    TurnResolutionType resolution      = TurnResolutionType::UNRESOLVED;
    TurnAllocationRule allocation_rule = TurnAllocationRule::SPEAKER_SELECTS_NEXT;
    SememicForm sememic_form           = SememicForm::PRIMARY_DENOTATION;
};
static_assert(sizeof(DiscourseTurnPod) == 32, "DiscourseTurnPod must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<DiscourseTurnPod>, "DiscourseTurnPod must be trivially copyable.");

// ============================================================================
// 7. Speech-Act Claims, Contradiction Events & Instinctive Trait Profiles
// ============================================================================

struct alignas(8) ClaimPod {
    uint32_t speaker_agent_id   = 0u;
    uint32_t listener_agent_id  = 0u;
    int64_t  claimed_value      = 0;
    uint32_t fact_id            = 0u;
    uint32_t referenced_fact_id = 0u;
    float    claimed_confidence = 1.0f;
    uint16_t tome_id            = static_cast<uint16_t>(TOME_PHYSICAL_REALITY);
    uint8_t  sememic_form       = static_cast<uint8_t>(SememicForm::PRIMARY_DENOTATION);
    bool     is_intentional_lie = false;
};
static_assert(sizeof(ClaimPod) == 32, "ClaimPod must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<ClaimPod>, "ClaimPod must be trivially copyable.");

enum MindEpistemicEventKind : uint8_t {
    MIND_EVENT_INTUITIVE_LEAP         = 0u,
    MIND_EVENT_CONTRADICTION_DETECTED = 1u,
    MIND_EVENT_MISREFERENCE_CORRECTED = 2u,
    MIND_EVENT_KNOWLEDGE_ATTAINED     = 3u
};

struct alignas(8) MindEpistemicEventPod {
    uint32_t agent_id       = 0u;
    uint32_t fact_id        = 0u;
    uint32_t other_agent_id = 0u;
    uint16_t tome_id        = static_cast<uint16_t>(TOME_PHYSICAL_REALITY);
    uint8_t  event_kind     = MIND_EVENT_INTUITIVE_LEAP;
    uint8_t  priority       = static_cast<uint8_t>(StimulusPriority::NEW_UNKNOWN);
};
static_assert(sizeof(MindEpistemicEventPod) == 16, "MindEpistemicEventPod must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<MindEpistemicEventPod>, "MindEpistemicEventPod must be trivially copyable.");

struct alignas(4) InstinctiveTraitWeightsPod {
    float fear              = 0.5f;
    float curiosity         = 0.5f;
    float guilt             = 0.5f;
    float loyalty           = 0.5f;
    float self_preservation = 0.5f;
    float trust_in_listener = 0.5f;
};
static_assert(sizeof(InstinctiveTraitWeightsPod) == 24, "InstinctiveTraitWeightsPod must be 24 bytes.");
static_assert(std::is_trivially_copyable_v<InstinctiveTraitWeightsPod>, "InstinctiveTraitWeightsPod must be trivially copyable.");

} // namespace ideam::core
