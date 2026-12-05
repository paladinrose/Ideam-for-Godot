#pragma once

/**
 * @file workflow_profile.h
 * @brief Tier 4 (`WorkflowTool`) composite preference and orchestration bundle.
 *
 * Bundles:
 * - Per-`SmartTool` preference overrides (`smart_tool_overrides`: `tool_id -> Ref<SmartToolProfile>`)
 *   that bypass normal user preferences strictly while this workflow executes inside a `ToolContext`.
 * - `BridgeTool` wiring rules (`bridge_wiring` Dictionary).
 * - Optional `TaskGraphResource` path (`task_graph_path`) for TaskGraph / ProcGen orchestration.
 * - Semantic tags and `help_topic_id`.
 *
 * @note Thread-safety: `WorkflowProfile` is a Godot `Resource`; mutations and `ToolContext`
 *       override stack operations must occur on the Godot main thread.
 */

#include "export.h"
#include "godot/tools/smart/smart_tool_profile.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Serializable Tier 4 workflow configuration bundling SmartTool overrides, bridge wiring, and task graph paths.
 */
class IDEAM_FOUNDATION_API WorkflowProfile : public godot::Resource {
    GDCLASS(WorkflowProfile, godot::Resource)

private:
    godot::StringName workflow_id_;
    godot::String profile_name_ = "Default Workflow";
    godot::Dictionary smart_tool_overrides_; ///< tool_id (String/StringName) -> Ref<SmartToolProfile>
    godot::Dictionary bridge_wiring_;        ///< bridge_id (String) -> config Dictionary
    godot::String task_graph_path_;          ///< Optional res:// path to TaskGraphResource
    godot::PackedStringArray semantic_tags_;
    godot::StringName help_topic_id_;

protected:
    static void _bind_methods();

public:
    WorkflowProfile() = default;
    ~WorkflowProfile() override = default;

    /** @brief Sets the workflow identifier associated with this profile. */
    void set_workflow_id(const godot::StringName &p_id) { workflow_id_ = p_id; }
    /** @brief Returns the workflow identifier. */
    [[nodiscard]] godot::StringName get_workflow_id() const { return workflow_id_; }

    /** @brief Sets the human-readable profile name. */
    void set_profile_name(const godot::String &p_name) { profile_name_ = p_name; }
    /** @brief Returns the human-readable profile name. */
    [[nodiscard]] godot::String get_profile_name() const { return profile_name_; }

    /** @brief Replaces the `tool_id -> SmartToolProfile` override map. */
    void set_smart_tool_overrides(const godot::Dictionary &p_overrides) { smart_tool_overrides_ = p_overrides; }
    /** @brief Returns the `tool_id -> SmartToolProfile` override map. */
    [[nodiscard]] godot::Dictionary get_smart_tool_overrides() const { return smart_tool_overrides_; }
    /** @brief Sets or clears a scoped `SmartToolProfile` override for `p_tool_id`. */
    void set_smart_tool_override(
            const godot::StringName &p_tool_id,
            const godot::Ref<SmartToolProfile> &p_profile);
    /** @brief Returns the `SmartToolProfile` override registered for `p_tool_id`, or null. */
    [[nodiscard]] godot::Ref<SmartToolProfile> get_smart_tool_override(const godot::StringName &p_tool_id) const;

    /** @brief Sets `BridgeTool` wiring rules (`bridge_id -> config Dictionary`). */
    void set_bridge_wiring(const godot::Dictionary &p_wiring) { bridge_wiring_ = p_wiring; }
    /** @brief Returns `BridgeTool` wiring rules. */
    [[nodiscard]] godot::Dictionary get_bridge_wiring() const { return bridge_wiring_; }

    /** @brief Sets the optional `res://` path to a `TaskGraphResource` executed by this workflow. */
    void set_task_graph_path(const godot::String &p_path) { task_graph_path_ = p_path; }
    /** @brief Returns the optional `TaskGraphResource` path. */
    [[nodiscard]] godot::String get_task_graph_path() const { return task_graph_path_; }

    /** @brief Sets semantic tags describing this workflow profile. */
    void set_semantic_tags(const godot::PackedStringArray &p_tags) { semantic_tags_ = p_tags; }
    /** @brief Returns semantic tags describing this workflow profile. */
    [[nodiscard]] godot::PackedStringArray get_semantic_tags() const { return semantic_tags_; }

    /** @brief Sets the Help/Tutorial topic ID for this workflow profile. */
    void set_help_topic_id(const godot::StringName &p_topic) { help_topic_id_ = p_topic; }
    /** @brief Returns the Help/Tutorial topic ID. */
    [[nodiscard]] godot::StringName get_help_topic_id() const { return help_topic_id_; }

    /** @brief Pushes all configured `smart_tool_overrides` onto `p_context`. */
    void apply_overrides_to_context(const godot::Ref<ToolContext> &p_context) const;
    /** @brief Pops all configured `smart_tool_overrides` from `p_context`. */
    void release_overrides_from_context(const godot::Ref<ToolContext> &p_context) const;
};

} // namespace ideam::godot_ext
