#pragma once

/**
 * @file tutorial_macro_recorder.h
 * @brief Authoring utility hooking `IdeamUndoRedo::commit_action()` to record `TutorialResource` steps.
 *
 * @note Thread-safety: Observes `IdeamUndoRedo` and emits Godot signals on the main thread.
 */

#include "export.h"
#include "godot/tutorials/resources/tutorial_resource.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Records committed `IdeamUndoRedo` actions into sequential `TutorialStepResource` entries.
 */
class IDEAM_FOUNDATION_API TutorialMacroRecorder : public godot::RefCounted {
    GDCLASS(TutorialMacroRecorder, godot::RefCounted)

private:
    godot::Ref<TutorialResource> recorded_tutorial_;
    godot::StringName observer_id_;
    bool recording_ = false;
    int32_t step_seq_ = 0;

    void _on_undo_redo_committed(const godot::String &p_action_name, bool p_executed);

protected:
    static void _bind_methods();

public:
    TutorialMacroRecorder();
    ~TutorialMacroRecorder() override;

    /**
     * @brief Begins recording executed `IdeamUndoRedo` commits into a new `TutorialResource`.
     * @param p_tutorial_id Identifier assigned to the recorded `TutorialResource`.
     * @param p_title Human-readable title for the recorded tutorial.
     */
    void start_recording(
            const godot::StringName &p_tutorial_id,
            const godot::String &p_title = "Recorded Tutorial");

    /**
     * @brief Stops recording, unregisters the Undo/Redo observer, and returns the recorded `TutorialResource`.
     * @return Recorded `TutorialResource` (may be null if recording was never started).
     */
    godot::Ref<TutorialResource> stop_recording();

    /** @brief Returns `true` while actively recording Undo/Redo commits. */
    [[nodiscard]] bool is_recording() const noexcept { return recording_; }
    /** @brief Returns the `TutorialResource` populated by the current or most recent session. */
    [[nodiscard]] godot::Ref<TutorialResource> get_recorded_tutorial() const { return recorded_tutorial_; }
};

} // namespace ideam::godot_ext
