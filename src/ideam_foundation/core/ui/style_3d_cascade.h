#pragma once

/**
 * @file style_3d_cascade.h
 * @brief Pure C++26 CSS-like 3D styling cascade PODs and specificity evaluators.
 *
 * Extracted from legacy `IdeamDesign` so `ideam_foundation` (`Theme3DResource`,
 * `Style3DResource`, `IdeamGizmoStyleResolver`) and downstream packs (`IdeamDesign`,
 * `IdeamMaterials`) share one cycle-free cascade substrate with zero `godot_cpp` coupling.
 *
 * @note Layer isolation: Pure C++26 STL with zero `godot_cpp` dependencies.
 */

#include <algorithm>
#include <bit>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

/// Wildcard / unset hierarchical `SemanticRoleID`.
inline constexpr uint32_t SEMANTIC_ROLE_NONE = 0x00000000u;

/// Dedicated `0x07xxxxxx` bitpath prefix reserved for diegetic 3D gizmo roles.
inline constexpr uint32_t SEMANTIC_ROLE_GIZMO_BASE = 0x07000000u;

/**
 * @brief CSS-style `@layer` cascade precedence for `Style3DResource` and `Theme3DResource`.
 */
enum class StyleCascadeLayer : uint8_t {
    LAYER_ARCHETYPE_DEFAULT  = 0, ///< Default component geometry, handle shapes, and proportions.
    LAYER_BLUEPRINT_ROOM     = 1, ///< Architectural room or workspace baseline style.
    LAYER_THEME_ERA          = 2, ///< Cultural, historical, or visual era theme.
    LAYER_DAMAGE_OR_WEAR     = 3, ///< Weathering, decay, or structural state overrides.
    LAYER_DREAM_SURREALISM   = 4, ///< Dynamic surreal/dream-world morphing overrides.
    LAYER_USER_CUSTOMIZATION = 5  ///< Player or designer bespoke overrides.
};

/**
 * @brief 32-byte POD cascade evaluation key for `Style3DResource` rule resolution.
 *
 * @note Alignment: `alignas(16)`, trivially copyable, 32 bytes.
 */
struct alignas(16) Style3DCascadeKeyPod {
    uint32_t rule_id                       = 0u;                                        ///< 4B (0..4)
    uint32_t semantic_role_selector        = SEMANTIC_ROLE_NONE;                        ///< 4B (4..8)
    uint32_t parent_role_selector          = SEMANTIC_ROLE_NONE;                        ///< 4B (8..12)
    uint32_t required_nuclear_seme_mask    = 0u;                                        ///< 4B (12..16)
    uint32_t required_peripheral_seme_mask = 0u;                                        ///< 4B (16..20)
    int16_t priority                       = 0;                                         ///< 2B (20..22)
    uint16_t specificity                   = 0u;                                        ///< 2B (22..24)
    StyleCascadeLayer layer                = StyleCascadeLayer::LAYER_ARCHETYPE_DEFAULT; ///< 1B (24)
    uint8_t is_important                   = 0u;                                        ///< 1B (25)
    uint8_t reserved[6]                    = {};                                        ///< 6B (26..32) -> 32B total
};

static_assert(std::is_trivially_copyable_v<Style3DCascadeKeyPod>, "Style3DCascadeKeyPod must be trivially copyable.");
static_assert(sizeof(Style3DCascadeKeyPod) == 32, "Style3DCascadeKeyPod must be 32 bytes.");

/**
 * @brief Evaluates whether `p_candidate_role` matches `p_selector_role` along the
 *        4-byte `[Category:8][Role:8][SubRole:8][Variant:8]` taxonomic bitpath.
 * @param p_selector_role Selector bitpath (`0` acts as a wildcard).
 * @param p_candidate_role Candidate bitpath to test.
 * @return Matched byte depth (`0` = no match, `1..4` = specificity depth; wildcard returns `1`).
 */
[[nodiscard]] constexpr uint8_t match_semantic_role_hierarchy(
    uint32_t p_selector_role,
    uint32_t p_candidate_role
) noexcept {
    if (p_selector_role == SEMANTIC_ROLE_NONE) {
        return 1u;
    }
    if (p_selector_role == p_candidate_role) {
        return 4u;
    }
    if ((p_selector_role & 0x000000FFu) == 0u &&
        (p_selector_role & 0xFFFFFF00u) == (p_candidate_role & 0xFFFFFF00u)) {
        return 3u;
    }
    if ((p_selector_role & 0x0000FFFFu) == 0u &&
        (p_selector_role & 0xFFFF0000u) == (p_candidate_role & 0xFFFF0000u)) {
        return 2u;
    }
    if ((p_selector_role & 0x00FFFFFFu) == 0u &&
        (p_selector_role & 0xFF000000u) == (p_candidate_role & 0xFF000000u)) {
        return 1u;
    }
    return 0u;
}

/**
 * @brief Computes deterministic CSS-like specificity from role depth, parent selector, and seme masks.
 * @param p_role_selector Semantic role selector bitpath.
 * @param p_parent_selector Optional parent role selector bitpath.
 * @param p_nuclear_mask Required nuclear seme bitmask.
 * @param p_peripheral_mask Required peripheral seme bitmask.
 * @return Clamped 16-bit specificity score.
 */
[[nodiscard]] constexpr uint16_t compute_style_3d_specificity(
    uint32_t p_role_selector,
    uint32_t p_parent_selector,
    uint32_t p_nuclear_mask,
    uint32_t p_peripheral_mask
) noexcept {
    uint32_t score = 0u;
    if (p_role_selector != SEMANTIC_ROLE_NONE) {
        if ((p_role_selector & 0x000000FFu) != 0u) {
            score += 400u;
        } else if ((p_role_selector & 0x0000FF00u) != 0u) {
            score += 300u;
        } else if ((p_role_selector & 0x00FF0000u) != 0u) {
            score += 200u;
        } else {
            score += 100u;
        }
    }
    if (p_parent_selector != SEMANTIC_ROLE_NONE) {
        score += 150u;
    }
    score += static_cast<uint32_t>(std::popcount(p_nuclear_mask)) * 50u;
    score += static_cast<uint32_t>(std::popcount(p_peripheral_mask)) * 20u;
    return static_cast<uint16_t>(std::min<uint32_t>(65535u, score));
}

/**
 * @brief Checks whether a `Style3DCascadeKeyPod` matches a candidate role, parent, and seme bitmasks.
 */
[[nodiscard]] constexpr bool style_cascade_matches(
    const Style3DCascadeKeyPod &p_rule,
    uint32_t p_candidate_role,
    uint32_t p_parent_role,
    uint32_t p_candidate_nuclear_mask,
    uint32_t p_candidate_peripheral_mask
) noexcept {
    if (match_semantic_role_hierarchy(p_rule.semantic_role_selector, p_candidate_role) == 0u) {
        return false;
    }
    if (p_rule.parent_role_selector != SEMANTIC_ROLE_NONE &&
        match_semantic_role_hierarchy(p_rule.parent_role_selector, p_parent_role) == 0u) {
        return false;
    }
    if ((p_candidate_nuclear_mask & p_rule.required_nuclear_seme_mask) != p_rule.required_nuclear_seme_mask) {
        return false;
    }
    if ((p_candidate_peripheral_mask & p_rule.required_peripheral_seme_mask) != p_rule.required_peripheral_seme_mask) {
        return false;
    }
    return true;
}

/**
 * @brief Compares two cascade keys according to `!important > layer > priority > specificity`.
 * @return `true` if `p_candidate` beats or ties `p_incumbent` (allowing later rules to win ties).
 */
[[nodiscard]] constexpr bool style_cascade_beats(
    const Style3DCascadeKeyPod &p_candidate,
    const Style3DCascadeKeyPod &p_incumbent
) noexcept {
    if (p_candidate.is_important != p_incumbent.is_important) {
        return p_candidate.is_important > p_incumbent.is_important;
    }
    if (p_candidate.layer != p_incumbent.layer) {
        return static_cast<uint8_t>(p_candidate.layer) > static_cast<uint8_t>(p_incumbent.layer);
    }
    if (p_candidate.priority != p_incumbent.priority) {
        return p_candidate.priority > p_incumbent.priority;
    }
    return p_candidate.specificity >= p_incumbent.specificity;
}

} // namespace ideam::core
