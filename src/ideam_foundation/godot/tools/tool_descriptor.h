#pragma once

/**
 * @file tool_descriptor.h
 * @brief Shared metadata resource describing any Ideam tool across all five tiers.
 *
 * Describes tools across:
 * 1. DomainTool   — Single-plugin atomic control/editor.
 * 2. BridgeTool   — Managed cross-plugin bridge / workspace.
 * 3. SmartTool    — Stateful single-domain tool (preferences, templates, asset banks).
 * 4. WorkflowTool — Multi-plugin smart workflow orchestrator.
 * 5. AgentTool    — SLM/LLM-driven cognitive tool.
 *
 * Consumed by `ToolRegistry`, `AgentToolBridge`, and `IdeamTutorials`.
 *
 * @note Thread-safety: `ToolDescriptor` is a Godot `Resource`; mutations and property
 *       queries must occur on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Architectural tier classification for registered Ideam tools.
 */
enum ToolTier : int32_t {
    TOOL_TIER_DOMAIN   = 1, ///< Tier 1: DomainTool (single-plugin atomic editor/control).
    TOOL_TIER_BRIDGE   = 2, ///< Tier 2: BridgeTool (cross-plugin workspace/bridge).
    TOOL_TIER_SMART    = 3, ///< Tier 3: SmartTool (stateful preferences, templates, banks).
    TOOL_TIER_WORKFLOW = 4, ///< Tier 4: WorkflowTool (multi-plugin orchestrator).
    TOOL_TIER_AGENT    = 5  ///< Tier 5: AgentTool (SLM/LLM cognitive bridge).
};

/**
 * @brief Serializable metadata `Resource` describing a registered Ideam tool across tiers 1–5.
 */
class IDEAM_FOUNDATION_API ToolDescriptor : public godot::Resource {
    GDCLASS(ToolDescriptor, godot::Resource)

private:
    godot::StringName tool_id_;
    ToolTier tier_ = TOOL_TIER_DOMAIN;
    godot::StringName plugin_id_;
    godot::String display_name_;
    godot::String description_;
    godot::PackedStringArray handled_classes_;
    godot::PackedStringArray semantic_tags_;
    godot::StringName help_topic_id_;
    godot::PackedStringArray tutorial_ids_;
    godot::Dictionary input_schema_;

protected:
    static void _bind_methods();

public:
    ToolDescriptor() = default;
    ~ToolDescriptor() override = default;

    /** @brief Sets the unique identifier for this tool (e.g. `"Spline2DEditor"`). */
    void set_tool_id(const godot::StringName &p_id) { tool_id_ = p_id; }
    /** @brief Returns the unique identifier for this tool. */
    [[nodiscard]] godot::StringName get_tool_id() const { return tool_id_; }

    /** @brief Sets the 5-tier architectural level of this tool. */
    void set_tier(ToolTier p_tier) { tier_ = p_tier; }
    /** @brief Returns the 5-tier architectural level of this tool. */
    [[nodiscard]] ToolTier get_tier() const noexcept { return tier_; }

    /** @brief Sets the owning plugin/pack identifier used for grouped unregistration. */
    void set_plugin_id(const godot::StringName &p_plugin_id) { plugin_id_ = p_plugin_id; }
    /** @brief Returns the owning plugin/pack identifier. */
    [[nodiscard]] godot::StringName get_plugin_id() const { return plugin_id_; }

    /** @brief Sets the human-readable UI display name for this tool. */
    void set_display_name(const godot::String &p_name) { display_name_ = p_name; }
    /** @brief Returns the human-readable UI display name for this tool. */
    [[nodiscard]] godot::String get_display_name() const { return display_name_; }

    /** @brief Sets the detailed human/agent-facing tool summary. */
    void set_description(const godot::String &p_desc) { description_ = p_desc; }
    /** @brief Returns the detailed tool summary. */
    [[nodiscard]] godot::String get_description() const { return description_; }

    /** @brief Sets the Godot class names handled by this tool. */
    void set_handled_classes(const godot::PackedStringArray &p_classes) { handled_classes_ = p_classes; }
    /** @brief Returns the Godot class names handled by this tool. */
    [[nodiscard]] godot::PackedStringArray get_handled_classes() const { return handled_classes_; }

    /** @brief Sets semantic search and rubric tags associated with this tool. */
    void set_semantic_tags(const godot::PackedStringArray &p_tags) { semantic_tags_ = p_tags; }
    /** @brief Returns semantic search and rubric tags associated with this tool. */
    [[nodiscard]] godot::PackedStringArray get_semantic_tags() const { return semantic_tags_; }

    /** @brief Sets the documentation/tutorial topic ID dispatched on Help requests. */
    void set_help_topic_id(const godot::StringName &p_topic) { help_topic_id_ = p_topic; }
    /** @brief Returns the documentation/tutorial topic ID. */
    [[nodiscard]] godot::StringName get_help_topic_id() const { return help_topic_id_; }

    /** @brief Sets interactive tutorial IDs linked to this tool. */
    void set_tutorial_ids(const godot::PackedStringArray &p_ids) { tutorial_ids_ = p_ids; }
    /** @brief Returns interactive tutorial IDs linked to this tool. */
    [[nodiscard]] godot::PackedStringArray get_tutorial_ids() const { return tutorial_ids_; }

    /** @brief Sets the optional JSON-compatible input parameter schema for agent tool calling. */
    void set_input_schema(const godot::Dictionary &p_schema) { input_schema_ = p_schema; }
    /** @brief Returns the optional JSON-compatible input parameter schema. */
    [[nodiscard]] godot::Dictionary get_input_schema() const { return input_schema_; }

    /**
     * @brief Exports this descriptor as a JSON-compatible schema `Dictionary`.
     * @return Dictionary containing `tool_id`, `tier`, `tier_name`, `plugin_id`, metadata, and optional `input_schema`.
     */
    [[nodiscard]] godot::Dictionary to_schema_dictionary() const;

    /**
     * @brief Converts a `ToolTier` enum value into its canonical string label.
     * @param p_tier Tool tier enum value.
     * @return Human-readable tier name (`"DomainTool"`..`"AgentTool"`, or `"Unknown"`).
     */
    [[nodiscard]] static godot::String tier_to_string(ToolTier p_tier);
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ToolTier);
