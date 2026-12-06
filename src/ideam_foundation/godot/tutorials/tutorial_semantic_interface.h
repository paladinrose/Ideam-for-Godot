#pragma once

/**
 * @file tutorial_semantic_interface.h
 * @brief Neutral Tier 0 semantic prompt interface decoupling `ideam_foundation` tutorials from `linguistics`.
 *
 * Higher-tier packs (e.g., `ideam_narrative_ai`'s `IdeamLinguistics` in E1.1) can register an
 * `ITutorialSemanticProvider` under `TUTORIAL_SEMANTIC_SERVICE_ID` via `ToolRegistry::register_service()`
 * (`ToolServiceHook::service_ptr` and/or `ToolServiceHook::invoke` supporting actions
 * `"compile_prompt_to_slm_constraints"`, `"tokenize_and_normalize_prompt"`, and
 * `"score_prompt_similarity"`), enabling `TutorialSLMBridge` to leverage linguistic parsing
 * with zero upward DLL dependencies.
 *
 * @note Thread-safety: Service lookups on `ToolRegistry` and Godot String/Variant calls must run
 *       on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/** @brief `ToolRegistry` service identifier used by packs supplying semantic prompt parsing for tutorials. */
inline constexpr const char *TUTORIAL_SEMANTIC_SERVICE_ID = "tutorials.semantic_prompt_provider";

/**
 * @brief Abstract provider interface registered via `ToolRegistry` (`ToolServiceHook::service_ptr`)
 *        to compile SLM constraints, normalize tokens, and score tutorial prompt similarity.
 */
class IDEAM_FOUNDATION_API ITutorialSemanticProvider {
public:
    virtual ~ITutorialSemanticProvider() = default;

    /**
     * @brief Compiles `p_prompt` into grammar/SLM constraint metadata.
     * @param p_prompt Natural-language user query.
     * @return Dictionary describing compiled constraints for SLM/offline dispatch.
     */
    [[nodiscard]] virtual godot::Dictionary compile_prompt_to_slm_constraints(
            const godot::String &p_prompt) const = 0;

    /**
     * @brief Tokenizes and normalizes `p_prompt` into lowercase canonical terms.
     * @param p_prompt Natural-language user query.
     * @return Normalized token array.
     */
    [[nodiscard]] virtual godot::PackedStringArray tokenize_and_normalize_prompt(
            const godot::String &p_prompt) const = 0;

    /**
     * @brief Computes normalized similarity between two prompts/descriptions in `[0.0f, 1.0f]`.
     * @param p_prompt_a First prompt text.
     * @param p_prompt_b Second prompt or tutorial text.
     * @return Similarity score in `[0.0f, 1.0f]`.
     */
    [[nodiscard]] virtual float score_prompt_similarity(
            const godot::String &p_prompt_a,
            const godot::String &p_prompt_b) const = 0;
};

} // namespace ideam::godot_ext
