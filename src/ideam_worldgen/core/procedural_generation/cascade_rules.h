#pragma once

/**
 * @file cascade_rules.h
 * @brief Pure C++26 CSS-Style Cascading `AnalysisRulePOD`, `GenerationRulePOD`, and `CascadeRuleEngine`.
 */

#include "export.h"
#include "core/procedural_generation/procgen_common.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/** @brief Target relationship scope for cascading analysis and generation rules. */
enum class PatternRuleScope : uint8_t {
    SELF        = 0, ///< Applies strictly to the matched node/slot (`:host`).
    CHILDREN    = 1, ///< Direct parent -> child relationship (`>`).
    DESCENDANTS = 2, ///< Any ancestor -> descendant relationship (` `).
    SIBLINGS    = 3, ///< Co-occurring sibling nodes under the same parent (`~` / `+`).
    ALL         = 4  ///< Applies to both self and descendants.
};

/** @brief Cascade precedence layer determining override and Quantum Darwinism relaxation order. */
enum class PatternCascadeLayer : uint8_t {
    LAYER_DOMAIN              = 0, ///< Root token admission (e.g., `Node3D[name$="_cell"]`).
    LAYER_HIERARCHY_PARENT    = 1, ///< Parent acceptance (e.g., `CastleGrounds | CastleRuins`).
    LAYER_SIBLING_DEPENDENCY  = 2, ///< Required/forbidden siblings (e.g., `requires TowerStairs`).
    LAYER_CHILD_CARDINALITY   = 3, ///< Min/max child counts (e.g., `TowerLanding [0..3]`).
    LAYER_SPATIAL_SOCKET      = 4, ///< 2D/3D spatial port/socket adjacency.
    LAYER_VARIANT_DETAIL      = 5, ///< Decorative / property range overrides (first to relax in QD).
    LAYER_PINNED_OVERRIDE     = 6  ///< Designer-pinned landmark overrides (`!important`).
};

/** @brief Bitflags controlling which reflection features `ProceduralPatterner` harvests. */
enum class AnalysisDirectiveFlags : uint32_t {
    NONE                         = 0u,
    FOLLOW_SCENE_HIERARCHY       = 1u << 0,
    USE_NODE_NAMES_AS_TOKENS     = 1u << 1,
    EXTRACT_PARENT_ACCEPTANCE    = 1u << 2,
    EXTRACT_CHILD_CARDINALITY    = 1u << 3,
    EXTRACT_SIBLING_REQUIREMENTS = 1u << 4,
    EXTRACT_SPATIAL_OFFSETS      = 1u << 5,
    EXTRACT_PROPERTY_RANGES      = 1u << 6,
    IGNORE_NON_MATCHING_NODES    = 1u << 7
};

/** @brief Operation performed by a compiled `GenerationRulePOD`. */
enum class GenerationRuleOp : uint8_t {
    ADMIT_ARCHETYPE             = 0, ///< Filters valid tokens for a slot by `ReflectionSignaturePOD`.
    ACCEPT_PARENTS              = 1, ///< Restricts parent slot token mask.
    ACCEPT_CHILDREN_CARDINALITY = 2, ///< Enforces `[min_count, max_count]` + sibling dependencies.
    REQUIRE_SIBLING             = 3, ///< Requires a sibling token under the same parent.
    FORBID_SIBLING              = 4, ///< Forbids a sibling token under the same parent.
    ALLOW_SPATIAL_NEIGHBOR      = 5, ///< Port/socket directional adjacency constraint.
    CONSTRAIN_PROPERTY_RANGE    = 6  ///< Constrains reflected numeric/vector property to `[min, max]`.
};

/**
 * @brief Flat 64-byte DOD representation of a cascading `AnalysisRule`.
 *
 * @note Alignment & Layout: 64-byte cache-line aligned, trivially copyable POD.
 */
struct alignas(64) AnalysisRulePOD {
    ReflectionSignaturePOD selector{};                                      ///< 32B: Class, name prefix/suffix, props/methods/signals.
    uint32_t rule_id                 = 0;                                   ///< 4B
    uint32_t parent_rule_id          = 0xFFFFFFFFu;                         ///< 4B: Parent AnalysisRule in the cascade.
    uint32_t directives_mask         = 0;                                   ///< 4B: `AnalysisDirectiveFlags` bitmask.
    int32_t  priority                = 0;                                   ///< 4B
    uint32_t specificity             = 0;                                   ///< 4B: Computed CSS-style selector specificity.
    float    property_range_min      = 0.0f;                                ///< 4B
    float    property_range_max      = 1.0f;                                ///< 4B
    PatternRuleScope scope           = PatternRuleScope::ALL;               ///< 1B
    PatternCascadeLayer layer        = PatternCascadeLayer::LAYER_DOMAIN;   ///< 1B
    uint8_t  is_important            = 0;                                   ///< 1B
    uint8_t  ignore_unmatched        = 0;                                   ///< 1B -> 64B total.
};
static_assert(sizeof(AnalysisRulePOD) == 64, "AnalysisRulePOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<AnalysisRulePOD>, "AnalysisRulePOD must be trivially copyable.");

/**
 * @brief Flat 64-byte DOD representation of a cascading `GenerationRule` inside a `ProceduralPattern`.
 *
 * @note Alignment & Layout: 64-byte cache-line aligned, trivially copyable POD.
 */
struct alignas(64) GenerationRulePOD {
    ReflectionSignaturePOD selector{};                                       ///< 32B: Selector matching target token/cell.
    uint32_t rule_id                 = 0;                                    ///< 4B
    uint32_t parent_rule_id          = 0xFFFFFFFFu;                          ///< 4B: Parent GenerationRule in the cascade.
    uint32_t target_token_mask_index = 0;                                    ///< 4B: Index into `BitmaskDomain256POD` table.
    uint32_t required_sibling_token  = 0xFFFFFFFFu;                          ///< 4B: Required co-occurring sibling token.
    uint32_t forbidden_sibling_token = 0xFFFFFFFFu;                          ///< 4B: Forbidden co-occurring sibling token.
    uint16_t min_occurrences         = 0;                                    ///< 2B
    uint16_t max_occurrences         = 1;                                    ///< 2B
    int16_t  priority                = 0;                                    ///< 2B
    uint16_t specificity             = 0;                                    ///< 2B: CSS specificity score.
    PatternRuleScope scope           = PatternRuleScope::SELF;               ///< 1B
    PatternCascadeLayer layer        = PatternCascadeLayer::LAYER_DOMAIN;    ///< 1B
    GenerationRuleOp operation       = GenerationRuleOp::ADMIT_ARCHETYPE;    ///< 1B
    uint8_t  is_important            = 0;                                    ///< 1B -> 64B total.
};
static_assert(sizeof(GenerationRulePOD) == 64, "GenerationRulePOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<GenerationRulePOD>, "GenerationRulePOD must be trivially copyable.");

/**
 * @brief Stateless pure C++26 CSS-cascade compiler, specificity calculator, and selector narrowing engine.
 */
class IDEAM_WORLDGEN_API CascadeRuleEngine {
public:
    /** @brief Computes specificity score for an `AnalysisRulePOD`. */
    [[nodiscard]] static uint32_t compute_analysis_specificity(const AnalysisRulePOD &p_rule) noexcept;

    /** @brief Computes clamped 16-bit specificity score for a `GenerationRulePOD`. */
    [[nodiscard]] static uint16_t compute_generation_specificity(const GenerationRulePOD &p_rule) noexcept;

    /** @brief Propagates inherited selector fields and directives from `p_parent` into wildcard fields of `r_child`. */
    static void narrow_child_analysis_rule(
        const AnalysisRulePOD &p_parent,
        AnalysisRulePOD &r_child
    ) noexcept;

    /** @brief Propagates inherited selector fields and `!important` from `p_parent` into wildcard fields of `r_child`. */
    static void narrow_child_generation_rule(
        const GenerationRulePOD &p_parent,
        GenerationRulePOD &r_child
    ) noexcept;

    /** @brief Sorts analysis rules in CSS cascade precedence order (`!important > layer > priority > specificity > rule_id`). */
    static void sort_analysis_rules_by_cascade(std::span<AnalysisRulePOD> r_rules) noexcept;

    /** @brief Sorts generation rules in CSS cascade precedence order (`!important > layer > priority > specificity > rule_id`). */
    static void sort_generation_rules_by_cascade(std::span<GenerationRulePOD> r_rules) noexcept;

    /** @brief Constructs a `ReflectionSignaturePOD` from class/object names, optional prefix/suffix, and trait masks. */
    [[nodiscard]] static ReflectionSignaturePOD build_candidate_signature(
        std::string_view p_class_name,
        std::string_view p_object_name,
        std::string_view p_matched_prefix = {},
        std::string_view p_matched_suffix = {},
        uint32_t p_group_or_tag_mask = 0u,
        uint32_t p_property_mask = 0u,
        uint32_t p_method_mask = 0u,
        uint32_t p_signal_mask = 0u
    ) noexcept;

    /** @brief Strips `p_suffix` from `p_name` when present to derive a canonical token name. */
    [[nodiscard]] static std::string_view strip_suffix_if_present(
        std::string_view p_name,
        std::string_view p_suffix
    ) noexcept;
};

} // namespace ideam::core
