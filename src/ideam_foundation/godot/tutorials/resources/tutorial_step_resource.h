#pragma once

/**
 * @file tutorial_step_resource.h
 * @brief Data-layer resource representing a single guided learning step in `IdeamTutorials`.
 *
 * @note Thread-safety: `godot::Resource`; mutate and read properties on the Godot main thread.
 */

#include "core/tutorials/tutorial_common.h"
#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Godot-exposed validation mode for a `TutorialStepResource`.
 */
enum TutorialCompletionMode : int32_t {
    MANUAL_CHECKBOX        = static_cast<int32_t>(core::tutorials::TutorialCompletionMode::MANUAL_CHECKBOX),        ///< Manual user toggle.
    PROPERTY_EQUALS        = static_cast<int32_t>(core::tutorials::TutorialCompletionMode::PROPERTY_EQUALS),        ///< Target Control property equals `expected_value`.
    SIGNAL_EMITTED         = static_cast<int32_t>(core::tutorials::TutorialCompletionMode::SIGNAL_EMITTED),         ///< Target signal emitted.
    UNDO_REDO_ACTION_MATCH = static_cast<int32_t>(core::tutorials::TutorialCompletionMode::UNDO_REDO_ACTION_MATCH), ///< Matching `IdeamUndoRedo` action committed.
    TASK_GRAPH_VALIDATED   = static_cast<int32_t>(core::tutorials::TutorialCompletionMode::TASK_GRAPH_VALIDATED)    ///< Target TaskGraph control passes validation.
};

/**
 * @brief Resource describing an individual step within a `TutorialResource`.
 */
class IDEAM_FOUNDATION_API TutorialStepResource : public godot::Resource {
    GDCLASS(TutorialStepResource, godot::Resource)

private:
    godot::StringName step_id_;
    godot::String title_;
    godot::String markdown_body_;
    TutorialCompletionMode completion_mode_ = MANUAL_CHECKBOX;
    godot::String target_ui_selector_;
    godot::StringName target_property_;
    godot::Variant expected_value_;
    godot::String expected_action_name_;
    godot::Callable auto_demonstrate_callable_;
    godot::PackedStringArray semantic_tags_;

protected:
    static void _bind_methods();

public:
    TutorialStepResource() = default;
    ~TutorialStepResource() override = default;

    /** @brief Sets the unique step identifier within the owning tutorial. */
    void set_step_id(const godot::StringName &p_id) { step_id_ = p_id; }
    /** @brief Returns the step identifier. */
    [[nodiscard]] godot::StringName get_step_id() const { return step_id_; }

    /** @brief Sets the human-readable step title. */
    void set_title(const godot::String &p_title) { title_ = p_title; }
    /** @brief Returns the human-readable step title. */
    [[nodiscard]] godot::String get_title() const { return title_; }

    /** @brief Sets the BBCode/rich instruction body displayed in the checklist card. */
    void set_markdown_body(const godot::String &p_body) { markdown_body_ = p_body; }
    /** @brief Returns the instruction body text. */
    [[nodiscard]] godot::String get_markdown_body() const { return markdown_body_; }

    /** @brief Sets the step completion mode (`TutorialCompletionMode`). */
    void set_completion_mode(TutorialCompletionMode p_mode) { completion_mode_ = p_mode; }
    /** @brief Returns the step completion mode. */
    [[nodiscard]] TutorialCompletionMode get_completion_mode() const noexcept { return completion_mode_; }

    /** @brief Sets the `ideam_ui_selector` metadata tag, node name, or relative path of the target Control. */
    void set_target_ui_selector(const godot::String &p_selector) { target_ui_selector_ = p_selector; }
    /** @brief Returns the target UI selector string. */
    [[nodiscard]] godot::String get_target_ui_selector() const { return target_ui_selector_; }

    /** @brief Sets the property name checked when `completion_mode` is `PROPERTY_EQUALS` (or `TASK_GRAPH_VALIDATED`). */
    void set_target_property(const godot::StringName &p_prop) { target_property_ = p_prop; }
    /** @brief Returns the target property name. */
    [[nodiscard]] godot::StringName get_target_property() const { return target_property_; }

    /** @brief Sets the expected `Variant` value for `PROPERTY_EQUALS` validation. */
    void set_expected_value(const godot::Variant &p_value) { expected_value_ = p_value; }
    /** @brief Returns the expected `Variant` value. */
    [[nodiscard]] godot::Variant get_expected_value() const { return expected_value_; }

    /** @brief Sets the expected action or signal name for `UNDO_REDO_ACTION_MATCH` / `SIGNAL_EMITTED`. */
    void set_expected_action_name(const godot::String &p_action) { expected_action_name_ = p_action; }
    /** @brief Returns the expected action or signal name. */
    [[nodiscard]] godot::String get_expected_action_name() const { return expected_action_name_; }

    /** @brief Sets an optional `Callable` invoked when the user clicks "Show Me". */
    void set_auto_demonstrate_callable(const godot::Callable &p_cb) { auto_demonstrate_callable_ = p_cb; }
    /** @brief Returns the optional auto-demonstrate `Callable`. */
    [[nodiscard]] godot::Callable get_auto_demonstrate_callable() const { return auto_demonstrate_callable_; }

    /** @brief Sets semantic search/matching tags associated with this step. */
    void set_semantic_tags(const godot::PackedStringArray &p_tags) { semantic_tags_ = p_tags; }
    /** @brief Returns semantic search/matching tags associated with this step. */
    [[nodiscard]] godot::PackedStringArray get_semantic_tags() const { return semantic_tags_; }
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::TutorialCompletionMode);
