#pragma once

/**
 * @file tutorial_input_validator.h
 * @brief Guided UI Layer validator evaluating `TutorialStepResource` completion criteria.
 *
 * Resolves `ideam_ui_selector` metadata tags across the active `SceneTree`, evaluates
 * `PROPERTY_EQUALS` and `TASK_GRAPH_VALIDATED` checks, and observes `IdeamUndoRedo`
 * commits for `UNDO_REDO_ACTION_MATCH` auto-completion.
 *
 * @note Thread-safety: Traverses `SceneTree` nodes and emits Godot signals; use on the main thread.
 */

#include "export.h"
#include "godot/tutorials/resources/tutorial_resource.h"
#include "godot/tutorials/tutorial_progress_tracker.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Evaluates interactive tutorial step completion criteria across Editor and Runtime UIs.
 */
class IDEAM_FOUNDATION_API TutorialInputValidator : public godot::RefCounted {
    GDCLASS(TutorialInputValidator, godot::RefCounted)

private:
    godot::Ref<TutorialResource> active_tutorial_;
    godot::Ref<TutorialProgressTracker> progress_tracker_;
    godot::StringName undo_observer_id_;
    bool listening_ = false;

    static godot::Control *_find_control_recursive(godot::Node *p_root, const godot::String &p_selector);

protected:
    static void _bind_methods();

public:
    TutorialInputValidator();
    ~TutorialInputValidator() override;

    /** @brief Assigns the active `TutorialResource` being monitored for step completion. */
    void set_active_tutorial(const godot::Ref<TutorialResource> &p_tutorial) { active_tutorial_ = p_tutorial; }
    /** @brief Returns the active `TutorialResource`. */
    [[nodiscard]] godot::Ref<TutorialResource> get_active_tutorial() const { return active_tutorial_; }

    /** @brief Assigns the `TutorialProgressTracker` updated when steps auto-validate. */
    void set_progress_tracker(const godot::Ref<TutorialProgressTracker> &p_tracker) { progress_tracker_ = p_tracker; }
    /** @brief Returns the bound `TutorialProgressTracker`. */
    [[nodiscard]] godot::Ref<TutorialProgressTracker> get_progress_tracker() const { return progress_tracker_; }

    /** @brief Registers the `IdeamUndoRedo` commit observer for automatic action matching. */
    void start_listening();
    /** @brief Unregisters the `IdeamUndoRedo` commit observer. */
    void stop_listening();

    /**
     * @brief Resolves a `Control` by `NodePath`, `ideam_ui_selector` metadata, or node name.
     * @param p_search_root Root node to search from (falls back to `SceneTree::get_root()` when `nullptr`).
     * @param p_selector Target selector path, metadata tag, or node name.
     * @return Matching `Control`, or `nullptr` if not found.
     */
    [[nodiscard]] static godot::Control *resolve_ui_selector(
            godot::Node *p_search_root,
            const godot::String &p_selector);

    /**
     * @brief Evaluates `PROPERTY_EQUALS` or `TASK_GRAPH_VALIDATED` criteria for a single step.
     * @param p_step Step resource to inspect.
     * @param p_search_root Optional root node for selector resolution.
     * @return `true` if the step's live criterion currently passes.
     */
    bool validate_step(const godot::Ref<TutorialStepResource> &p_step, godot::Node *p_search_root = nullptr);

    /**
     * @brief Polls all incomplete `PROPERTY_EQUALS` and `TASK_GRAPH_VALIDATED` steps in `active_tutorial`.
     * @param p_search_root Optional root node for selector resolution.
     */
    void poll_active_tutorial(godot::Node *p_search_root = nullptr);

    /**
     * @brief Notifies the validator of a committed Undo/Redo action name.
     * @param p_action_name Human-readable action title.
     */
    void notify_undo_redo_action(const godot::String &p_action_name);

    /**
     * @brief Notifies the validator that a named signal was emitted from an optional UI selector.
     * @param p_signal_name Signal name emitted.
     * @param p_ui_selector Optional UI selector matching `step->get_target_ui_selector()`.
     */
    void notify_signal_emitted(const godot::StringName &p_signal_name, const godot::String &p_ui_selector = "");
};

} // namespace ideam::godot_ext
