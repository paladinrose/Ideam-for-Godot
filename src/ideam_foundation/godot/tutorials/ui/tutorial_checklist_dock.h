#pragma once

/**
 * @file tutorial_checklist_dock.h
 * @brief Guided UI Layer collapsible checklist dock rendering `TutorialResource` steps.
 *
 * Displays interactive step checkboxes, completion telemetry via `CircularGauge`,
 * Spotlight/Show-Me step actions, and live synchronization with `TutorialProgressTracker`
 * and `TutorialInputValidator`.
 *
 * @note Thread-safety: Scene-tree `VBoxContainer`; child controls are constructed lazily in `_ready()`
 *       and all updates must occur on the Godot main thread.
 */

#include "export.h"
#include "godot/controls/circular_gauge.h"
#include "godot/tutorials/resources/tutorial_resource.h"
#include "godot/tutorials/tutorial_progress_tracker.h"
#include "godot/tutorials/ui/tutorial_input_validator.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Interactive tutorial checklist panel combining progress tracking and step validation.
 */
class IDEAM_FOUNDATION_API TutorialChecklistDock : public godot::VBoxContainer {
    GDCLASS(TutorialChecklistDock, godot::VBoxContainer)

private:
    godot::Ref<TutorialResource> tutorial_;
    godot::Ref<TutorialProgressTracker> progress_tracker_;
    godot::Ref<TutorialInputValidator> validator_;

    godot::HBoxContainer *header_bar_     = nullptr;
    CircularGauge *progress_gauge_        = nullptr;
    godot::Label *title_label_            = nullptr;
    godot::Label *progress_label_         = nullptr;
    godot::Button *reset_btn_             = nullptr;
    godot::ScrollContainer *steps_scroll_ = nullptr;
    godot::VBoxContainer *steps_vbox_     = nullptr;

    void _ensure_services();
    void _ensure_ui();
    void _rebuild_step_rows();
    void _update_progress_gauge();

protected:
    static void _bind_methods();

public:
    TutorialChecklistDock();
    ~TutorialChecklistDock() override;

    void _ready() override;

    /** @brief Assigns the active `TutorialResource`, starts validation listening, and rebuilds rows. */
    void set_tutorial(const godot::Ref<TutorialResource> &p_tutorial);
    /** @brief Returns the currently displayed `TutorialResource`. */
    [[nodiscard]] godot::Ref<TutorialResource> get_tutorial() const { return tutorial_; }

    /** @brief Replaces the `TutorialProgressTracker` used to persist step states. */
    void set_progress_tracker(const godot::Ref<TutorialProgressTracker> &p_tracker);
    /** @brief Returns the active `TutorialProgressTracker` (lazily instantiated on demand). */
    [[nodiscard]] godot::Ref<TutorialProgressTracker> get_progress_tracker();

    /** @brief Returns the active `TutorialInputValidator` (lazily instantiated on demand). */
    [[nodiscard]] godot::Ref<TutorialInputValidator> get_validator();

    /** @brief Internal handler for step checkbox toggles. */
    void _on_step_checkbox_toggled(bool p_pressed, const godot::StringName &p_step_id);
    /** @brief Internal handler for step spotlight button presses. */
    void _on_step_spotlight_pressed(const godot::StringName &p_step_id);
    /** @brief Internal handler for step auto-demonstration button presses. */
    void _on_step_demonstrate_pressed(const godot::StringName &p_step_id);
    /** @brief Internal handler invoked when `TutorialInputValidator` auto-completes a step. */
    void _on_step_auto_validated(const godot::StringName &p_tutorial_id, const godot::StringName &p_step_id);
    /** @brief Internal handler for resetting the active tutorial's progress. */
    void _on_reset_pressed();
};

} // namespace ideam::godot_ext
