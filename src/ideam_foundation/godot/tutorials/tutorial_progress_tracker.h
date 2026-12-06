#pragma once

/**
 * @file tutorial_progress_tracker.h
 * @brief Persistent step-completion tracker across Editor and exported Runtime sessions.
 *
 * Reads and writes `ConfigFile` progress identically in the Godot Editor
 * (`res://.ideam_tutorials_progress.cfg`) and exported games (`user://tutorial_progress.cfg`).
 *
 * @note Thread-safety: Uses Godot `ConfigFile` and emits signals; call on the Godot main thread.
 */

#include "export.h"
#include "godot/tutorials/resources/tutorial_resource.h"

#include <godot_cpp/classes/config_file.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Tracks and persists completed `TutorialStepResource` entries per tutorial ID.
 */
class IDEAM_FOUNDATION_API TutorialProgressTracker : public godot::RefCounted {
    GDCLASS(TutorialProgressTracker, godot::RefCounted)

private:
    godot::Ref<godot::ConfigFile> config_;
    godot::String storage_path_;

protected:
    static void _bind_methods();

public:
    TutorialProgressTracker();
    ~TutorialProgressTracker() override = default;

    /** @brief Returns the active `ConfigFile` storage path. */
    [[nodiscard]] godot::String get_storage_path() const { return storage_path_; }
    /** @brief Updates the storage path and loads progress from that file if present. */
    void set_storage_path(const godot::String &p_path);

    /** @brief Loads persisted step completion flags from `storage_path`. */
    bool load_progress();
    /** @brief Saves step completion flags to `storage_path`. */
    bool save_progress() const;

    /**
     * @brief Marks a step completed or incomplete, saves progress, and emits `step_completion_changed`.
     * @param p_tutorial_id Owning tutorial identifier.
     * @param p_step_id Step identifier within the tutorial.
     * @param p_completed Completion flag (`true` by default).
     */
    void mark_step_completed(
            const godot::StringName &p_tutorial_id,
            const godot::StringName &p_step_id,
            bool p_completed = true);

    /** @brief Returns `true` if `p_step_id` is recorded as completed under `p_tutorial_id`. */
    [[nodiscard]] bool is_step_completed(
            const godot::StringName &p_tutorial_id,
            const godot::StringName &p_step_id) const;

    /** @brief Computes the fraction `[0.0, 1.0]` of completed steps in `p_tutorial`. */
    [[nodiscard]] float get_completion_ratio(const godot::Ref<TutorialResource> &p_tutorial) const;

    /** @brief Clears all persisted step flags for `p_tutorial_id` and saves if modified. */
    void reset_tutorial(const godot::StringName &p_tutorial_id);
};

} // namespace ideam::godot_ext
