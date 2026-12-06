#pragma once

/**
 * @file tutorial_resource.h
 * @brief Data-layer resource holding a complete guided tutorial (`TutorialStepResource` sequence).
 *
 * @note Thread-safety: `godot::Resource`; mutate and inspect on the Godot main thread.
 */

#include "core/tutorials/tutorial_common.h"
#include "export.h"
#include "godot/graphs/ideam_graph_resource.h"
#include "godot/tutorials/resources/tutorial_step_resource.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Execution context applicability for a `TutorialResource`.
 */
enum TutorialTargetContext : int32_t {
    CONTEXT_EDITOR  = static_cast<int32_t>(core::tutorials::TutorialTargetContext::CONTEXT_EDITOR),  ///< Editor only.
    CONTEXT_RUNTIME = static_cast<int32_t>(core::tutorials::TutorialTargetContext::CONTEXT_RUNTIME), ///< Runtime only.
    CONTEXT_BOTH    = static_cast<int32_t>(core::tutorials::TutorialTargetContext::CONTEXT_BOTH)     ///< Both Editor and Runtime.
};

/**
 * @brief Guided tutorial asset containing ordered `TutorialStepResource` items and metadata.
 */
class IDEAM_FOUNDATION_API TutorialResource : public godot::Resource {
    GDCLASS(TutorialResource, godot::Resource)

private:
    godot::StringName tutorial_id_;
    godot::String title_;
    godot::String description_;
    godot::TypedArray<TutorialStepResource> steps_;
    godot::PackedStringArray required_active_plugins_;
    TutorialTargetContext target_context_ = CONTEXT_BOTH;
    godot::Ref<IdeamGraphResource> prerequisite_graph_;
    godot::PackedStringArray help_topic_ids_;
    godot::PackedStringArray semantic_tags_;

protected:
    static void _bind_methods();

public:
    TutorialResource() = default;
    ~TutorialResource() override = default;

    /** @brief Sets the unique tutorial identifier. */
    void set_tutorial_id(const godot::StringName &p_id) { tutorial_id_ = p_id; }
    /** @brief Returns the unique tutorial identifier. */
    [[nodiscard]] godot::StringName get_tutorial_id() const { return tutorial_id_; }

    /** @brief Sets the human-readable tutorial title. */
    void set_title(const godot::String &p_title) { title_ = p_title; }
    /** @brief Returns the tutorial title. */
    [[nodiscard]] godot::String get_title() const { return title_; }

    /** @brief Sets the tutorial summary description. */
    void set_description(const godot::String &p_desc) { description_ = p_desc; }
    /** @brief Returns the tutorial summary description. */
    [[nodiscard]] godot::String get_description() const { return description_; }

    /** @brief Replaces the ordered array of `TutorialStepResource` entries. */
    void set_steps(const godot::TypedArray<TutorialStepResource> &p_steps) { steps_ = p_steps; }
    /** @brief Returns the ordered array of `TutorialStepResource` entries. */
    [[nodiscard]] godot::TypedArray<TutorialStepResource> get_steps() const { return steps_; }
    /** @brief Appends a non-null `TutorialStepResource` to the tutorial. */
    void add_step(const godot::Ref<TutorialStepResource> &p_step);

    /** @brief Sets the list of ecosystem plugin names required for this tutorial. */
    void set_required_active_plugins(const godot::PackedStringArray &p_plugins) { required_active_plugins_ = p_plugins; }
    /** @brief Returns the list of required ecosystem plugin names. */
    [[nodiscard]] godot::PackedStringArray get_required_active_plugins() const { return required_active_plugins_; }

    /** @brief Sets the execution context applicability (`TutorialTargetContext`). */
    void set_target_context(TutorialTargetContext p_ctx) { target_context_ = p_ctx; }
    /** @brief Returns the execution context applicability. */
    [[nodiscard]] TutorialTargetContext get_target_context() const noexcept { return target_context_; }

    /** @brief Assigns an optional `IdeamGraphResource` encoding prerequisite steps or tutorials. */
    void set_prerequisite_graph(const godot::Ref<IdeamGraphResource> &p_graph) { prerequisite_graph_ = p_graph; }
    /** @brief Returns the optional prerequisite `IdeamGraphResource`. */
    [[nodiscard]] godot::Ref<IdeamGraphResource> get_prerequisite_graph() const { return prerequisite_graph_; }

    /** @brief Sets help topic identifiers routed to this tutorial by `ToolRegistry`. */
    void set_help_topic_ids(const godot::PackedStringArray &p_topics) { help_topic_ids_ = p_topics; }
    /** @brief Returns help topic identifiers handled by this tutorial. */
    [[nodiscard]] godot::PackedStringArray get_help_topic_ids() const { return help_topic_ids_; }

    /** @brief Sets semantic search/matching tags for co-pilot indexing. */
    void set_semantic_tags(const godot::PackedStringArray &p_tags) { semantic_tags_ = p_tags; }
    /** @brief Returns semantic search/matching tags. */
    [[nodiscard]] godot::PackedStringArray get_semantic_tags() const { return semantic_tags_; }
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::TutorialTargetContext);
