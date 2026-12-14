#pragma once

/**
 * @file linguistics_common.h
 * @brief Pure C++26 industry-standard NLP & DOD primitives for `IdeamLinguistics`.
 *
 * Strictly isolated from `godot_cpp` so `core/linguistics/` compiles under `pure_core_env`.
 *
 * Architecture:
 * - Hybrid Symbolic + Binary-Quantized Matryoshka (MRL) semantics (`SememeDescriptorPOD`, 64B)
 * - Universal Dependencies v2 (`UniversalPOS` / `LexicalCategory` & `UDDependencyRelation`)
 * - FrameNet / PropBank thematic roles & semantic frames (`SemanticFramePOD`, 32B)
 * - PanPhon 16-bit articulatory features & CMUdict ARPAbet G2P (`PhonemePOD`, 16B)
 * - SentencePiece / Hugging Face BPE subword tokenization (`BPEVocabEntryPOD`, `BPEMergeRulePOD`)
 * - Phonetic DTW utterance spans (`PhoneticUtteranceSpanPOD`, 32B), FrameNet clause instances
 *   (`FrameClauseInstancePOD`, 32B), and local 32-byte reflection signatures
 *   (`LinguisticReflectionSignaturePOD`) decoupled from `ideam_worldgen`.
 *
 * @note Thread-safety: All POD types are trivially copyable value types; concurrent workers may
 *       read shared tables freely and write only to disjoint `MemoryGrantPOD` partitions.
 */

#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

// ============================================================================
// Task Domain Constants & Stable Logic IDs
// ============================================================================

inline constexpr const char *LINGUISTICS_TASK_DOMAIN_NAME   = "IdeamLinguistics";
inline constexpr const char *LINGUISTICS_TASK_MANIFEST_PATH = "res://addons/ideam_narrative_ai/linguistics/linguistics_task_manifest.tres";
inline constexpr int LINGUISTICS_TASK_MANIFEST_VERSION      = 2;

/** @brief Stable Metadata task logic IDs for `IdeamLinguistics`. */
enum class LinguisticsMetadataLogicID : uint32_t {
    LexiconPhonemeFeatureIndex = 0,
    Count
};

/** @brief Stable Query task logic IDs for `IdeamLinguistics`. */
enum class LinguisticsQueryLogicID : uint32_t {
    SemeComponentialAffinity = 0,
    MatryoshkaBinaryHamming  = 1,
    Count
};

/** @brief Stable Transform task logic IDs for `IdeamLinguistics`. */
enum class LinguisticsTransformLogicID : uint32_t {
    PhoneticHammingLexemeDecode    = 0,
    WordNetSynsetHypernymPropagate = 1,
    BPESubwordAndMorphology        = 2,
    SemanticFrameAndSLMMask        = 3,
    Count
};

// ============================================================================
// Seme Bit Capacities & Phonological / Grammatical Enums
// ============================================================================

inline constexpr uint32_t SEME_BIT_CAPACITY           = 192u; ///< 3 x 64-bit words per bank.
inline constexpr uint32_t SYMBOLIC_SEME_BIT_CAPACITY  = 64u;  ///< Word 0 of `nuclear_seme_words`.
inline constexpr uint32_t MRL_NUCLEAR_BIT_CAPACITY    = 128u; ///< Words 1..2 of `nuclear_seme_words`.
inline constexpr uint32_t MRL_PERIPHERAL_BIT_CAPACITY = 192u; ///< Words 0..2 of `peripheral_seme_words`.

/**
 * @brief 16-bit PanPhon / Jakobson-Chomsky-Halle articulatory feature bitmask for `PhonemePOD`.
 * Ordered from most noise-resilient (Tier 1) to most noise-fragile (Tier 4).
 */
enum ArticulatoryFeatureBits : uint16_t {
    FEAT_NONE        = 0u,
    // Tier 1: Prosodic & Major Class Features (Highest Noise Resilience)
    FEAT_SYLLABIC    = 1u << 0,
    FEAT_SONORANT    = 1u << 1,
    FEAT_VOICED      = 1u << 2,
    // Tier 2: Vowel Space Features
    FEAT_VOWEL_HIGH  = 1u << 3,
    FEAT_VOWEL_LOW   = 1u << 4,
    FEAT_VOWEL_BACK  = 1u << 5,
    FEAT_VOWEL_ROUND = 1u << 6,
    // Tier 3: Manner of Articulation Features
    FEAT_CONTINUANT  = 1u << 7,
    FEAT_NASAL       = 1u << 8,
    FEAT_STRIDENT    = 1u << 9,
    FEAT_LATERAL     = 1u << 10,
    // Tier 4: Place of Articulation Features
    FEAT_LABIAL      = 1u << 11,
    FEAT_CORONAL     = 1u << 12,
    FEAT_ANTERIOR    = 1u << 13,
    FEAT_DORSAL      = 1u << 14,
    FEAT_GLOTTAL     = 1u << 15,

    FEAT_TIER1_PROSODIC_MASK = FEAT_SYLLABIC | FEAT_SONORANT | FEAT_VOICED,
    FEAT_TIER2_VOWEL_MASK    = FEAT_VOWEL_HIGH | FEAT_VOWEL_LOW | FEAT_VOWEL_BACK | FEAT_VOWEL_ROUND,
    FEAT_TIER3_MANNER_MASK   = FEAT_CONTINUANT | FEAT_NASAL | FEAT_STRIDENT | FEAT_LATERAL,
    FEAT_TIER4_PLACE_MASK    = FEAT_LABIAL | FEAT_CORONAL | FEAT_ANTERIOR | FEAT_DORSAL | FEAT_GLOTTAL
};

/** @brief Classification of morphological and BPE subword units. */
enum class MorphemeKind : uint8_t {
    FREE_ROOT          = 0,
    BOUND_PREFIX       = 1,
    BOUND_SUFFIX       = 2,
    INFLECTIONAL_AFFIX = 3,
    CLITIC             = 4,
    BPE_SUBWORD        = 5
};

/**
 * @brief Universal Dependencies v2 (`UPOS`) 17 Universal Part-of-Speech tags.
 */
enum class UniversalPOS : uint8_t {
    UNDEFINED   = 0,
    NOUN        = 1,
    VERB        = 2,
    ADJECTIVE   = 3,
    ADJ         = 3,
    ADVERB      = 4,
    ADV         = 4,
    ADPOSITION  = 5,
    ADP         = 5,
    PRONOUN     = 6,
    PRON        = 6,
    DETERMINER  = 7,
    DET         = 7,
    CONJUNCTION = 8,
    CCONJ       = 8,
    PARTICLE    = 9,
    PART        = 9,
    PROPN       = 10,
    NUM         = 11,
    AUX         = 12,
    SCONJ       = 13,
    INTJ        = 14,
    SYM         = 15,
    PUNCT       = 16
};

/// Backwards-compatible alias for lexical category callers across Ideam packs.
using LexicalCategory = UniversalPOS;

/** @brief Universal Dependencies v2 (`DepRel`) syntactic dependency relations. */
enum class UDDependencyRelation : uint8_t {
    DEP_NONE     = 0,
    DEP_ROOT     = 1,
    DEP_NSUBJ    = 2,
    DEP_OBJ      = 3,
    DEP_IOBJ     = 4,
    DEP_OBL      = 5,
    DEP_AMOD     = 6,
    DEP_NMOD     = 7,
    DEP_COMPOUND = 8,
    DEP_ADVMOD   = 9,
    DEP_NEG      = 10,
    DEP_CASE     = 11,
    DEP_CONJ     = 12,
    DEP_AUX      = 13
};

/** @brief WordNet / FrameNet lexical-semantic relation edge kinds. */
enum class WordNetRelationType : uint8_t {
    WN_HYPERNYM       = 0,
    WN_HYPONYM        = 1,
    WN_PART_HOLONYM   = 2,
    WN_PART_MERONYM   = 3,
    WN_ANTONYM        = 4,
    WN_ENTAILMENT     = 5,
    WN_CAUSE          = 6,
    WN_SIMILAR_TO     = 7,
    WN_DERIVATIONALLY = 8,
    WN_EVOKES_FRAME   = 9
};

/** @brief FrameNet / PropBank thematic participant roles (Frame Elements). */
enum class ThematicRole : uint8_t {
    ROLE_NONE       = 0,
    ROLE_AGENT      = 1,
    ROLE_PATIENT    = 2,
    ROLE_THEME      = 3,
    ROLE_RECIPIENT  = 4,
    ROLE_INSTRUMENT = 5,
    ROLE_LOCATION   = 6,
    ROLE_SOURCE     = 7,
    ROLE_GOAL       = 8,
    ROLE_TIME       = 9,
    ROLE_MANNER     = 10,
    ROLE_CAUSE      = 11
};

/** @brief High-level semantic domains organizing symbolic semes. */
enum class SemanticDomain : uint16_t {
    GENERAL           = 0,
    SPATIAL_TOPOLOGY  = 1,
    TEMPORAL_ERA      = 2,
    GENRE_AND_TONE    = 3,
    SYSTEM_MECHANIC   = 4,
    ENTITY_ONTOLOGY   = 5,
    CAPABILITY_ACTION = 6,
    AFFECT_AND_SOCIAL = 7,
    UI_AND_REFLECTION = 8
};

/** @brief Bitflags recording which Godot or NLP channels contributed to a `LinguisticProfilePOD`. */
enum LinguisticSourceChannelFlags : uint16_t {
    LING_SOURCE_NONE                 = 0u,
    LING_SOURCE_CLASS_HIERARCHY      = 1u << 0,
    LING_SOURCE_OBJECT_AND_NODE_NAME = 1u << 1,
    LING_SOURCE_NODE_GROUPS          = 1u << 2,
    LING_SOURCE_UI_TEXT_CONTROLS     = 1u << 3,
    LING_SOURCE_REFLECTED_PROPERTIES = 1u << 4,
    LING_SOURCE_REFLECTED_METHODS    = 1u << 5,
    LING_SOURCE_REFLECTED_SIGNALS    = 1u << 6,
    LING_SOURCE_OBJECT_METADATA      = 1u << 7,
    LING_SOURCE_EXPLICIT_RESOURCE    = 1u << 8,
    LING_SOURCE_SCENE_STATE          = 1u << 9,
    LING_SOURCE_MRL_EMBEDDING        = 1u << 10,
    LING_SOURCE_WORDNET_FRAMENET     = 1u << 11,
    LING_SOURCE_ALL                  = 0x0FFFu
};

/** @brief Canonical symbolic seme bit indices (`0..63` in `nuclear_seme_words[0]`). */
enum CanonicalSemeBit : uint32_t {
    // Spatial & Dimensional (0..11)
    SEME_BIT_DIM_1D             = 0,
    SEME_BIT_DIM_2D             = 1,
    SEME_BIT_DIM_3D             = 2,
    SEME_BIT_DIM_4D             = 3,
    SEME_BIT_SPATIAL_TOP_DOWN   = 4,
    SEME_BIT_SPATIAL_FIRST_PERS = 5,
    SEME_BIT_SPATIAL_THIRD_PERS = 6,
    SEME_BIT_SPATIAL_ISOMETRIC  = 7,
    SEME_BIT_SPATIAL_SIDE_VIEW  = 8,
    SEME_BIT_SPATIAL_XR_VR      = 9,
    SEME_BIT_SPATIAL_INTERIOR   = 10,
    SEME_BIT_SPATIAL_EXTERIOR   = 11,

    // Era & World Setting (12..21)
    SEME_BIT_ERA_ANCIENT        = 12,
    SEME_BIT_ERA_MEDIEVAL       = 13,
    SEME_BIT_ERA_RENAISSANCE    = 14,
    SEME_BIT_ERA_INDUSTRIAL     = 15,
    SEME_BIT_ERA_MODERN         = 16,
    SEME_BIT_ERA_FUTURISTIC     = 17,
    SEME_BIT_GENRE_FANTASY      = 18,
    SEME_BIT_GENRE_SCIFI        = 19,
    SEME_BIT_GENRE_GOTHIC_HORROR= 20,
    SEME_BIT_GENRE_MYSTERY      = 21,

    // Gameplay & System Mechanics (22..29)
    SEME_BIT_MECHANIC_RPG       = 22,
    SEME_BIT_MECHANIC_ACTION    = 23,
    SEME_BIT_MECHANIC_STRATEGY  = 24,
    SEME_BIT_MECHANIC_TURN_BASED= 25,
    SEME_BIT_MECHANIC_REAL_TIME = 26,
    SEME_BIT_MECHANIC_PUZZLE    = 27,
    SEME_BIT_MECHANIC_SIMULATION= 28,
    SEME_BIT_MECHANIC_PROCEDURAL= 29,

    // Ontology & Structural Role (30..43)
    SEME_BIT_ONTOLOGY_AGENT     = 30,
    SEME_BIT_ONTOLOGY_CREATURE  = 31,
    SEME_BIT_ONTOLOGY_PROP_ITEM = 32,
    SEME_BIT_ONTOLOGY_WEAPON    = 33,
    SEME_BIT_ONTOLOGY_GARMENT   = 34,
    SEME_BIT_ONTOLOGY_STRUCTURE = 35,
    SEME_BIT_ONTOLOGY_ROOM_SPACE= 36,
    SEME_BIT_ONTOLOGY_APERTURE  = 37,
    SEME_BIT_ONTOLOGY_VERTICAL  = 38,
    SEME_BIT_ONTOLOGY_CONTAINER = 39,
    SEME_BIT_ONTOLOGY_HAZARD    = 40,
    SEME_BIT_ONTOLOGY_LIGHT     = 41,
    SEME_BIT_ONTOLOGY_AUDIO     = 42,
    SEME_BIT_ONTOLOGY_SENSOR    = 43,

    // Capabilities, Affordances & States (44..55)
    SEME_BIT_CAP_MOVABLE        = 44,
    SEME_BIT_CAP_INTERACTIVE    = 45,
    SEME_BIT_CAP_COMMUNICATIVE  = 46,
    SEME_BIT_CAP_COMBAT         = 47,
    SEME_BIT_CAP_LOCKABLE       = 48,
    SEME_BIT_CAP_DESTRUCTIBLE   = 49,
    SEME_BIT_STATE_ACTIVE       = 50,
    SEME_BIT_STATE_LOCKED       = 51,
    SEME_BIT_STATE_DAMAGED      = 52,
    SEME_BIT_STATE_HIDDEN       = 53,
    SEME_BIT_AFFECT_POSITIVE    = 54,
    SEME_BIT_AFFECT_NEGATIVE    = 55,

    // Godot UI & Reflection Archetypes (56..63)
    SEME_BIT_UI_DISPLAY_TEXT    = 56,
    SEME_BIT_UI_TEXT_INPUT      = 57,
    SEME_BIT_UI_ACTION_TRIGGER  = 58,
    SEME_BIT_UI_VALUE_GAUGE     = 59,
    SEME_BIT_REFL_HAS_METHODS   = 60,
    SEME_BIT_REFL_HAS_SIGNALS   = 61,
    SEME_BIT_REFL_HAS_METADATA  = 62,
    SEME_BIT_REFL_SCRIPTED      = 63,

    SEME_BIT_DYNAMIC_HASH_START = 64
};

// ============================================================================
// Constexpr Hashing & UPOS Helpers
// ============================================================================

/**
 * @brief Deterministic case-insensitive ASCII FNV-1a 32-bit hash for linguistic tokens.
 * @param p_token Input token (`'-'` and `' '` normalize to `'_'`).
 * @return Non-zero 32-bit hash value.
 */
[[nodiscard]] constexpr uint32_t hash_linguistic_token(std::string_view p_token) noexcept {
    uint32_t hash = 2166136261u;
    for (char c : p_token) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (uc >= 'A' && uc <= 'Z') {
            uc = static_cast<unsigned char>(uc + ('a' - 'A'));
        }
        if (uc == '-' || uc == ' ') {
            uc = '_';
        }
        hash ^= static_cast<uint32_t>(uc);
        hash *= 16777619u;
    }
    return hash ? hash : 1u;
}

/** @brief Maps a 32-bit token hash into dynamic seme bit space `[64..191]`. */
[[nodiscard]] constexpr uint32_t hash_to_dynamic_seme_bit(uint32_t p_hash) noexcept {
    return SEME_BIT_DYNAMIC_HASH_START + ((p_hash ^ (p_hash >> 16u)) & 127u);
}

/** @brief Converts a Universal Dependencies `UPOS` tag string into `UniversalPOS`. */
[[nodiscard]] constexpr UniversalPOS parse_upos_tag(std::string_view p_upos) noexcept {
    const uint32_t h = hash_linguistic_token(p_upos);
    if (h == hash_linguistic_token("noun") || h == hash_linguistic_token("n")) return UniversalPOS::NOUN;
    if (h == hash_linguistic_token("verb") || h == hash_linguistic_token("v")) return UniversalPOS::VERB;
    if (h == hash_linguistic_token("adj") || h == hash_linguistic_token("adjective") ||
        h == hash_linguistic_token("a") || h == hash_linguistic_token("s")) {
        return UniversalPOS::ADJECTIVE;
    }
    if (h == hash_linguistic_token("adv") || h == hash_linguistic_token("adverb") ||
        h == hash_linguistic_token("r")) {
        return UniversalPOS::ADVERB;
    }
    if (h == hash_linguistic_token("adp") || h == hash_linguistic_token("adposition")) return UniversalPOS::ADPOSITION;
    if (h == hash_linguistic_token("pron") || h == hash_linguistic_token("pronoun")) return UniversalPOS::PRONOUN;
    if (h == hash_linguistic_token("det") || h == hash_linguistic_token("determiner")) return UniversalPOS::DETERMINER;
    if (h == hash_linguistic_token("cconj") || h == hash_linguistic_token("conjunction")) return UniversalPOS::CONJUNCTION;
    if (h == hash_linguistic_token("part") || h == hash_linguistic_token("particle")) return UniversalPOS::PARTICLE;
    if (h == hash_linguistic_token("propn") || h == hash_linguistic_token("proper_noun")) return UniversalPOS::PROPN;
    if (h == hash_linguistic_token("num") || h == hash_linguistic_token("numeral")) return UniversalPOS::NUM;
    if (h == hash_linguistic_token("aux") || h == hash_linguistic_token("auxiliary")) return UniversalPOS::AUX;
    if (h == hash_linguistic_token("sconj")) return UniversalPOS::SCONJ;
    if (h == hash_linguistic_token("intj") || h == hash_linguistic_token("interjection")) return UniversalPOS::INTJ;
    if (h == hash_linguistic_token("sym") || h == hash_linguistic_token("symbol")) return UniversalPOS::SYM;
    if (h == hash_linguistic_token("punct") || h == hash_linguistic_token("punctuation")) return UniversalPOS::PUNCT;
    return UniversalPOS::UNDEFINED;
}

/** @brief Converts `UniversalPOS` into its canonical UD v2 `UPOS` label. */
[[nodiscard]] constexpr std::string_view upos_to_string(UniversalPOS p_pos) noexcept {
    switch (p_pos) {
        case UniversalPOS::NOUN:        return "NOUN";
        case UniversalPOS::VERB:        return "VERB";
        case UniversalPOS::ADJECTIVE:   return "ADJ";
        case UniversalPOS::ADVERB:      return "ADV";
        case UniversalPOS::ADPOSITION:  return "ADP";
        case UniversalPOS::PRONOUN:     return "PRON";
        case UniversalPOS::DETERMINER:  return "DET";
        case UniversalPOS::CONJUNCTION: return "CCONJ";
        case UniversalPOS::PARTICLE:    return "PART";
        case UniversalPOS::PROPN:       return "PROPN";
        case UniversalPOS::NUM:         return "NUM";
        case UniversalPOS::AUX:         return "AUX";
        case UniversalPOS::SCONJ:       return "SCONJ";
        case UniversalPOS::INTJ:        return "INTJ";
        case UniversalPOS::SYM:         return "SYM";
        case UniversalPOS::PUNCT:       return "PUNCT";
        default:                        return "X";
    }
}

// ============================================================================
// DOD POD Structures (Aligned & Trivially Copyable)
// ============================================================================

/**
 * @brief Compact 16-byte DOD representation of a phoneme, its PanPhon articulatory bitmask,
 *        and its CMUdict ARPAbet symbol.
 * @note Alignment & Layout: `alignas(16)`, 16 bytes, trivially copyable.
 */
struct alignas(16) PhonemePOD {
    uint32_t phoneme_id        = 0;
    uint32_t ipa_codepoint     = 0;
    uint16_t articulatory_mask = 0;
    uint16_t duration_ms       = 80;
    uint8_t  sonority_rank     = 1;
    uint8_t  stress_level      = 0;
    char     arpabet_code[2]   = {'\0', '\0'};

    /** @brief Computes Hamming distance between this phoneme's articulatory mask and `p_other_mask`. */
    [[nodiscard]] constexpr uint32_t feature_distance(uint16_t p_other_mask) const noexcept {
        return static_cast<uint32_t>(std::popcount(static_cast<uint16_t>(articulatory_mask ^ p_other_mask)));
    }
};
static_assert(sizeof(PhonemePOD) == 16, "PhonemePOD must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<PhonemePOD>, "PhonemePOD must be trivially copyable.");

/**
 * @brief Atomic micro-component of meaning used in symbolic componential analysis.
 * @note Alignment & Layout: `alignas(16)`, 16 bytes, trivially copyable.
 */
struct alignas(16) SemeDescriptorPOD {
    uint32_t seme_id            = 0;
    uint32_t name_hash          = 0;
    uint16_t domain_id          = 0;
    uint16_t dimension_id       = 0;
    uint16_t antonym_seme_id    = 0xFFFFu;
    uint8_t  is_nuclear_default = 1;
    uint8_t  reserved           = 0;
};
static_assert(sizeof(SemeDescriptorPOD) == 16, "SemeDescriptorPOD must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<SemeDescriptorPOD>, "SemeDescriptorPOD must be trivially copyable.");

/**
 * @brief Hybrid neuro-symbolic semantic descriptor (64 bytes, `alignas(64)`).
 *
 * Unites 64-bit exact symbolic ontology invariants (`nuclear_seme_words[0]`), 128-bit
 * binary-quantized Matryoshka (MRL-128) core embeddings (`nuclear_seme_words[1..2]`), and
 * 192-bit peripheral/MRL-tail features (`peripheral_seme_words[0..2]`).
 *
 * @note Alignment & Layout: `alignas(64)`, 64 bytes, trivially copyable.
 */
struct alignas(64) SememeDescriptorPOD {
    std::array<uint64_t, 3> nuclear_seme_words{0ULL, 0ULL, 0ULL};
    std::array<uint64_t, 3> peripheral_seme_words{0ULL, 0ULL, 0ULL};
    uint32_t sememe_id           = 0;
    uint32_t canonical_name_hash = 0;
    float    emotive_valence     = 0.0f;
    uint8_t  sememic_form        = 2;
    uint8_t  taxeme_category     = 0;
    uint16_t primary_domain_id   = 0;

    /** @brief Clears all nuclear and peripheral seme bits. */
    constexpr void clear_bits() noexcept {
        nuclear_seme_words    = {0ULL, 0ULL, 0ULL};
        peripheral_seme_words = {0ULL, 0ULL, 0ULL};
    }

    constexpr void set_nuclear_bit(uint32_t p_bit) noexcept {
        if (p_bit < SEME_BIT_CAPACITY) {
            nuclear_seme_words[p_bit >> 6u] |= (1ULL << (p_bit & 63u));
        }
    }

    constexpr void clear_nuclear_bit(uint32_t p_bit) noexcept {
        if (p_bit < SEME_BIT_CAPACITY) {
            nuclear_seme_words[p_bit >> 6u] &= ~(1ULL << (p_bit & 63u));
        }
    }

    [[nodiscard]] constexpr bool test_nuclear_bit(uint32_t p_bit) const noexcept {
        return (p_bit < SEME_BIT_CAPACITY) &&
               ((nuclear_seme_words[p_bit >> 6u] & (1ULL << (p_bit & 63u))) != 0ULL);
    }

    constexpr void set_peripheral_bit(uint32_t p_bit) noexcept {
        if (p_bit < SEME_BIT_CAPACITY) {
            peripheral_seme_words[p_bit >> 6u] |= (1ULL << (p_bit & 63u));
        }
    }

    constexpr void clear_peripheral_bit(uint32_t p_bit) noexcept {
        if (p_bit < SEME_BIT_CAPACITY) {
            peripheral_seme_words[p_bit >> 6u] &= ~(1ULL << (p_bit & 63u));
        }
    }

    [[nodiscard]] constexpr bool test_peripheral_bit(uint32_t p_bit) const noexcept {
        return (p_bit < SEME_BIT_CAPACITY) &&
               ((peripheral_seme_words[p_bit >> 6u] & (1ULL << (p_bit & 63u))) != 0ULL);
    }

    [[nodiscard]] constexpr bool test_any_bit(uint32_t p_bit) const noexcept {
        return test_nuclear_bit(p_bit) || test_peripheral_bit(p_bit);
    }

    [[nodiscard]] constexpr uint64_t symbolic_ontology_word() const noexcept {
        return nuclear_seme_words[0];
    }

    [[nodiscard]] constexpr bool has_mrl_binary_embedding() const noexcept {
        return (nuclear_seme_words[1] | nuclear_seme_words[2]) != 0ULL;
    }

    constexpr void set_mrl_binary_embedding_128(uint64_t p_word0, uint64_t p_word1) noexcept {
        nuclear_seme_words[1] = p_word0;
        nuclear_seme_words[2] = p_word1;
    }

    [[nodiscard]] constexpr uint32_t mrl_hamming_distance_128(const SememeDescriptorPOD &p_other) const noexcept {
        return static_cast<uint32_t>(
            std::popcount(nuclear_seme_words[1] ^ p_other.nuclear_seme_words[1]) +
            std::popcount(nuclear_seme_words[2] ^ p_other.nuclear_seme_words[2])
        );
    }

    [[nodiscard]] constexpr float mrl_hamming_similarity_128(const SememeDescriptorPOD &p_other) const noexcept {
        if (!has_mrl_binary_embedding() || !p_other.has_mrl_binary_embedding()) {
            return 0.0f;
        }
        const uint32_t dist = mrl_hamming_distance_128(p_other);
        return std::clamp(1.0f - (static_cast<float>(dist) / 128.0f), 0.0f, 1.0f);
    }

    [[nodiscard]] constexpr uint32_t nuclear_popcount() const noexcept {
        return static_cast<uint32_t>(
            std::popcount(nuclear_seme_words[0]) +
            std::popcount(nuclear_seme_words[1]) +
            std::popcount(nuclear_seme_words[2])
        );
    }

    [[nodiscard]] constexpr uint32_t peripheral_popcount() const noexcept {
        return static_cast<uint32_t>(
            std::popcount(peripheral_seme_words[0]) +
            std::popcount(peripheral_seme_words[1]) +
            std::popcount(peripheral_seme_words[2])
        );
    }

    constexpr void union_with(const SememeDescriptorPOD &p_other) noexcept {
        for (size_t i = 0; i < 3; ++i) {
            nuclear_seme_words[i]    |= p_other.nuclear_seme_words[i];
            peripheral_seme_words[i] |= p_other.peripheral_seme_words[i];
        }
    }

    [[nodiscard]] constexpr bool contains_all_nuclear(const SememeDescriptorPOD &p_required) const noexcept {
        return (nuclear_seme_words[0] & p_required.nuclear_seme_words[0]) == p_required.nuclear_seme_words[0];
    }

    [[nodiscard]] constexpr uint32_t compute_coherence_trait_mask32() const noexcept {
        const uint64_t folded = nuclear_seme_words[0] ^
                                std::rotl(nuclear_seme_words[1], 21) ^
                                std::rotl(nuclear_seme_words[2], 42);
        return static_cast<uint32_t>((folded & 0xFFFFFFFFULL) ^ (folded >> 32u));
    }
};
static_assert(sizeof(SememeDescriptorPOD) == 64, "SememeDescriptorPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<SememeDescriptorPOD>, "SememeDescriptorPOD must be trivially copyable.");

/**
 * @brief FrameNet / PropBank predicate-argument frame schema (32 bytes, `alignas(16)`).
 * @note Alignment & Layout: `alignas(16)`, 32 bytes, trivially copyable.
 */
struct alignas(16) SemanticFramePOD {
    uint32_t frame_id                     = 0;
    uint32_t frame_name_hash              = 0;
    uint32_t evoking_predicate_sememe_id  = 0xFFFFFFFFu;
    uint32_t required_agent_seme_mask32   = 0;
    uint32_t required_patient_seme_mask32 = 0;
    uint32_t required_instrument_mask32   = 0;
    uint32_t consequent_state_seme_mask32 = 0;
    uint16_t parent_frame_id              = 0xFFFFu;
    uint8_t  core_role_mask               = 0x07u;
    uint8_t  valence_polarity             = 128;
};
static_assert(sizeof(SemanticFramePOD) == 32, "SemanticFramePOD must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<SemanticFramePOD>, "SemanticFramePOD must be trivially copyable.");

/**
 * @brief Directed ontological edge in the WordNet / FrameNet graph (`source -> target`).
 * @note Alignment & Layout: `alignas(16)`, 16 bytes, trivially copyable.
 */
struct alignas(16) SynsetRelationPOD {
    uint32_t source_sememe_id    = 0;
    uint32_t target_sememe_id    = 0;
    float    relation_weight     = 1.0f;
    WordNetRelationType relation = WordNetRelationType::WN_HYPERNYM;
    uint8_t  reserved[3]         = {0};
};
static_assert(sizeof(SynsetRelationPOD) == 16, "SynsetRelationPOD must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<SynsetRelationPOD>, "SynsetRelationPOD must be trivially copyable.");

/**
 * @brief Subword token entry imported from Hugging Face `tokenizer.json` or SentencePiece `.vocab`.
 * @note Alignment & Layout: `alignas(16)`, 16 bytes, trivially copyable.
 */
struct alignas(16) BPEVocabEntryPOD {
    uint32_t bpe_token_id     = 0;
    uint32_t piece_hash       = 0;
    uint32_t mapped_sememe_id = 0xFFFFFFFFu;
    float    unigram_score    = 0.0f;
};
static_assert(sizeof(BPEVocabEntryPOD) == 16, "BPEVocabEntryPOD must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<BPEVocabEntryPOD>, "BPEVocabEntryPOD must be trivially copyable.");

/**
 * @brief Byte-Pair Encoding merge rule `(left_token_id, right_token_id) -> merged_token_id`.
 * @note Alignment & Layout: `alignas(16)`, 16 bytes, trivially copyable.
 */
struct alignas(16) BPEMergeRulePOD {
    uint32_t left_token_id   = 0;
    uint32_t right_token_id  = 0;
    uint32_t merged_token_id = 0;
    uint32_t priority_rank   = 0;
};
static_assert(sizeof(BPEMergeRulePOD) == 16, "BPEMergeRulePOD must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<BPEMergeRulePOD>, "BPEMergeRulePOD must be trivially copyable.");

/**
 * @brief Minimal morphological or BPE subword unit linking form to meaning.
 * @note Alignment & Layout: `alignas(16)`, 32 bytes, trivially copyable.
 */
struct alignas(16) MorphemePOD {
    uint32_t     morpheme_id        = 0;
    uint32_t     form_string_hash   = 0;
    uint32_t     phoneme_csr_offset = 0;
    uint16_t     phoneme_count      = 0;
    uint16_t     primary_seme_id    = 0;
    uint64_t     seme_modifier_mask = 0ULL;
    MorphemeKind kind               = MorphemeKind::FREE_ROOT;
    uint8_t      negates_root       = 0;
    uint8_t      category_shift     = 0;
    uint8_t      reserved[5]        = {0};
};
static_assert(sizeof(MorphemePOD) == 32, "MorphemePOD must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<MorphemePOD>, "MorphemePOD must be trivially copyable.");

/**
 * @brief Lexical entry binding a `SememeDescriptorPOD` to its `MorphemePOD` and `PhonemePOD` slices.
 * @note Alignment & Layout: `alignas(16)`, 32 bytes, trivially copyable.
 */
struct alignas(16) LexemePOD {
    uint32_t     lexeme_id           = 0;
    uint32_t     sememe_id           = 0;
    uint32_t     morpheme_csr_offset = 0;
    uint16_t     morpheme_count      = 0;
    uint16_t     lect_id             = 0;
    uint32_t     phoneme_csr_offset  = 0;
    uint16_t     phoneme_count       = 0;
    UniversalPOS category            = UniversalPOS::NOUN;
    uint8_t      register_formality  = 128;
    float        corpus_frequency    = 1.0f;
    uint32_t     slm_bpe_token_id    = 0xFFFFFFFFu;
};
static_assert(sizeof(LexemePOD) == 32, "LexemePOD must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<LexemePOD>, "LexemePOD must be trivially copyable.");

/**
 * @brief Dialect, sociolect, or situational register descriptor.
 * @note Alignment & Layout: `alignas(16)`, 32 bytes, trivially copyable.
 */
struct alignas(16) LectDescriptorPOD {
    uint16_t lect_id                 = 0;
    uint8_t  min_formality           = 0;
    uint8_t  max_formality           = 255;
    uint32_t lect_name_hash          = 0;
    uint64_t favored_peripheral_mask = 0ULL;
    uint16_t phoneme_shift_mask      = 0;
    uint16_t parent_lect_id          = 0;
    float    slm_logit_bias          = 1.0f;
    uint8_t  reserved[8]             = {0};
};
static_assert(sizeof(LectDescriptorPOD) == 32, "LectDescriptorPOD must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<LectDescriptorPOD>, "LectDescriptorPOD must be trivially copyable.");

/**
 * @brief Cache-aligned 64-byte per-object semantic profile harvested by `LinguisticObjectProfiler`.
 *
 * Shares an identical 48-byte prefix (`nuclear_seme_words` + `peripheral_seme_words`) with
 * `SememeDescriptorPOD` so query kernels can evaluate either buffer without branching.
 *
 * @note Alignment & Layout: `alignas(64)`, 64 bytes, trivially copyable.
 */
struct alignas(64) LinguisticProfilePOD {
    std::array<uint64_t, 3> nuclear_seme_words{0ULL, 0ULL, 0ULL};
    std::array<uint64_t, 3> peripheral_seme_words{0ULL, 0ULL, 0ULL};
    uint32_t primary_sememe_id   = 0;
    uint32_t object_name_hash    = 0;
    float    emotive_valence     = 0.0f;
    uint16_t source_channel_mask = LING_SOURCE_NONE;
    uint8_t  dominant_category   = static_cast<uint8_t>(UniversalPOS::NOUN);
    uint8_t  sememic_form        = 2;

    /** @brief Projects this profile into a `SememeDescriptorPOD`. */
    [[nodiscard]] constexpr SememeDescriptorPOD to_sememe_descriptor() const noexcept {
        SememeDescriptorPOD desc{};
        desc.nuclear_seme_words    = nuclear_seme_words;
        desc.peripheral_seme_words = peripheral_seme_words;
        desc.sememe_id             = primary_sememe_id;
        desc.canonical_name_hash   = object_name_hash;
        desc.emotive_valence       = emotive_valence;
        desc.sememic_form          = sememic_form;
        desc.taxeme_category       = dominant_category;
        return desc;
    }
};
static_assert(sizeof(LinguisticProfilePOD) == 64, "LinguisticProfilePOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<LinguisticProfilePOD>, "LinguisticProfilePOD must be trivially copyable.");

/**
 * @brief Contiguous slice of noisy `uint16_t` PanPhon articulatory masks for phonetic DTW decoding.
 * @note Alignment & Layout: `alignas(16)`, 32 bytes, trivially copyable.
 */
struct alignas(16) PhoneticUtteranceSpanPOD {
    uint32_t phoneme_stream_offset = 0;
    uint16_t phoneme_count         = 0;
    uint16_t preferred_lect_id     = 0;
    uint32_t expected_sememe_id    = 0xFFFFFFFFu;
    uint32_t decoded_lexeme_id     = 0xFFFFFFFFu;
    uint32_t decoded_sememe_id     = 0xFFFFFFFFu;
    float    phonetic_distance     = 1.0f;
    uint32_t honest_misreference   = 0;
};
static_assert(sizeof(PhoneticUtteranceSpanPOD) == 32, "PhoneticUtteranceSpanPOD must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<PhoneticUtteranceSpanPOD>, "PhoneticUtteranceSpanPOD must be trivially copyable.");

/**
 * @brief Staged predicate-argument clause `(Frame, Agent, Patient, Instrument)` evaluated in batch.
 * @note Alignment & Layout: `alignas(16)`, 32 bytes, trivially copyable.
 */
struct alignas(16) FrameClauseInstancePOD {
    uint32_t frame_id             = 0;
    uint32_t agent_sememe_id      = 0xFFFFFFFFu;
    uint32_t patient_sememe_id    = 0xFFFFFFFFu;
    uint32_t instrument_sememe_id = 0xFFFFFFFFu;
    float    role_fit_score       = 0.0f;
    uint32_t consequent_applied   = 0;
    uint32_t location_sememe_id   = 0xFFFFFFFFu;
    uint32_t reserved             = 0;
};
static_assert(sizeof(FrameClauseInstancePOD) == 32, "FrameClauseInstancePOD must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<FrameClauseInstancePOD>, "FrameClauseInstancePOD must be trivially copyable.");

/**
 * @brief Local 32-byte DOD reflection signature harvested by `LinguisticObjectProfiler`
 *        without coupling `ideam_narrative_ai` to `ideam_worldgen`.
 * @note Alignment & Layout: `alignas(16)`, 32 bytes, trivially copyable.
 */
struct alignas(16) LinguisticReflectionSignaturePOD {
    uint32_t class_name_hash     = 0;
    uint32_t object_name_hash    = 0;
    uint32_t name_prefix_hash    = 0;
    uint32_t name_suffix_hash    = 0;
    uint32_t group_or_tag_mask   = 0;
    uint32_t property_trait_mask = 0;
    uint32_t method_trait_mask   = 0;
    uint32_t signal_trait_mask   = 0;
};
static_assert(sizeof(LinguisticReflectionSignaturePOD) == 32, "LinguisticReflectionSignaturePOD must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<LinguisticReflectionSignaturePOD>, "LinguisticReflectionSignaturePOD must be trivially copyable.");

} // namespace ideam::core
