#pragma once

/**
 * @file tutorial_common.h
 * @brief Pure C++26 core enums, path constants, and lightweight helpers for `IdeamTutorials`.
 *
 * Shared across Editor and Runtime without Godot header dependencies.
 */

#include <cstdint>
#include <string_view>

namespace ideam::core::tutorials {

/**
 * @brief Validation policy determining how a tutorial step is marked complete.
 */
enum class TutorialCompletionMode : int32_t {
    MANUAL_CHECKBOX        = 0, ///< User manually toggles the step checkbox.
    PROPERTY_EQUALS        = 1, ///< Target Control property matches the expected Variant value.
    SIGNAL_EMITTED         = 2, ///< Named signal is emitted by the target Control/selector.
    UNDO_REDO_ACTION_MATCH = 3, ///< IdeamUndoRedo commits an action matching the expected name.
    TASK_GRAPH_VALIDATED   = 4  ///< Target TaskGraph UI/validator passes validation.
};

/**
 * @brief Execution environment applicability for a tutorial resource.
 */
enum class TutorialTargetContext : int32_t {
    CONTEXT_EDITOR  = 0, ///< Applicable only in the Godot Editor.
    CONTEXT_RUNTIME = 1, ///< Applicable only in exported runtime games.
    CONTEXT_BOTH    = 2  ///< Applicable in both Editor and Runtime contexts.
};

inline constexpr std::string_view EDITOR_PROGRESS_PATH  = "res://.ideam_tutorials_progress.cfg";
inline constexpr std::string_view RUNTIME_PROGRESS_PATH = "user://tutorial_progress.cfg";
inline constexpr std::string_view UI_SELECTOR_META_KEY  = "ideam_ui_selector";
inline constexpr std::string_view ECOSYSTEM_REGISTRY_PATH = "res://.ideam_registry.cfg";

/**
 * @brief Computes a clamped completion ratio in `[0.0f, 1.0f]`.
 * @param p_completed Number of completed steps.
 * @param p_total Total number of steps in the tutorial.
 * @return Clamped fraction in `[0.0f, 1.0f]`, or `0.0f` when `p_total == 0`.
 */
[[nodiscard]] constexpr float compute_completion_ratio(uint32_t p_completed, uint32_t p_total) noexcept {
    if (p_total == 0u) {
        return 0.0f;
    }
    return p_completed >= p_total ? 1.0f : static_cast<float>(p_completed) / static_cast<float>(p_total);
}

} // namespace ideam::core::tutorials
