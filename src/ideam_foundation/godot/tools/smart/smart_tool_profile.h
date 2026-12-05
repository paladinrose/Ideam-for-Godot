#pragma once

/**
 * @file smart_tool_profile.h
 * @brief Tier 3 (`SmartTool`) serializable preference, template, and custom asset bank profile.
 *
 * Stores:
 * - User preferences (`preferences` Dictionary).
 * - Custom template file paths (`custom_template_paths`).
 * - Named custom tool asset banks (`custom_asset_banks`, e.g. canvas brushes, garment packs).
 * - Semantic tags (`semantic_tags`) and `help_topic_id`.
 *
 * Designed to be embedded inside a Tier 4 `WorkflowProfile` so a workflow can override a
 * SmartTool's normal user preferences strictly within that workflow's `ToolContext`.
 *
 * @note Thread-safety: `SmartToolProfile` is a Godot `Resource`; mutations and queries must
 *       occur on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace ideam::godot_ext {

/**
 * @brief Serializable user/workflow preference, template, and asset bank profile for a Tier 3 `SmartTool`.
 */
class IDEAM_FOUNDATION_API SmartToolProfile : public godot::Resource {
    GDCLASS(SmartToolProfile, godot::Resource)

private:
    godot::StringName tool_id_;
    godot::String profile_name_ = "Default";
    godot::Dictionary preferences_;
    godot::PackedStringArray custom_template_paths_;
    godot::Dictionary custom_asset_banks_; ///< bank_name (String) -> PackedStringArray of res:// paths
    godot::PackedStringArray semantic_tags_;
    godot::StringName help_topic_id_;

protected:
    static void _bind_methods();

public:
    SmartToolProfile() = default;
    ~SmartToolProfile() override = default;

    /** @brief Sets the target `SmartTool` identifier associated with this profile. */
    void set_tool_id(const godot::StringName &p_id) { tool_id_ = p_id; }
    /** @brief Returns the target `SmartTool` identifier. */
    [[nodiscard]] godot::StringName get_tool_id() const { return tool_id_; }

    /** @brief Sets the human-readable profile name. */
    void set_profile_name(const godot::String &p_name) { profile_name_ = p_name; }
    /** @brief Returns the human-readable profile name. */
    [[nodiscard]] godot::String get_profile_name() const { return profile_name_; }

    /** @brief Replaces the key/value preference dictionary. */
    void set_preferences(const godot::Dictionary &p_prefs) { preferences_ = p_prefs; }
    /** @brief Returns the key/value preference dictionary. */
    [[nodiscard]] godot::Dictionary get_preferences() const { return preferences_; }

    /** @brief Sets a single preference entry `p_key` to `p_value`. */
    void set_preference(const godot::String &p_key, const godot::Variant &p_value);
    /** @brief Returns the preference value for `p_key`, or `p_default` if absent. */
    [[nodiscard]] godot::Variant get_preference(
            const godot::String &p_key,
            const godot::Variant &p_default = godot::Variant()) const;

    /** @brief Sets custom template `res://` resource paths. */
    void set_custom_template_paths(const godot::PackedStringArray &p_paths) { custom_template_paths_ = p_paths; }
    /** @brief Returns custom template `res://` resource paths. */
    [[nodiscard]] godot::PackedStringArray get_custom_template_paths() const { return custom_template_paths_; }

    /** @brief Replaces the named custom asset banks dictionary. */
    void set_custom_asset_banks(const godot::Dictionary &p_banks) { custom_asset_banks_ = p_banks; }
    /** @brief Returns the named custom asset banks dictionary. */
    [[nodiscard]] godot::Dictionary get_custom_asset_banks() const { return custom_asset_banks_; }
    /** @brief Returns the asset path list for `p_bank_name`, or an empty array if absent. */
    [[nodiscard]] godot::PackedStringArray get_asset_bank(const godot::String &p_bank_name) const;
    /** @brief Appends a unique `p_asset_path` to the named asset bank `p_bank_name`. */
    void add_asset_to_bank(const godot::String &p_bank_name, const godot::String &p_asset_path);

    /** @brief Sets semantic tags characterizing this profile. */
    void set_semantic_tags(const godot::PackedStringArray &p_tags) { semantic_tags_ = p_tags; }
    /** @brief Returns semantic tags characterizing this profile. */
    [[nodiscard]] godot::PackedStringArray get_semantic_tags() const { return semantic_tags_; }

    /** @brief Sets the Help/Tutorial topic identifier for this profile. */
    void set_help_topic_id(const godot::StringName &p_topic) { help_topic_id_ = p_topic; }
    /** @brief Returns the Help/Tutorial topic identifier. */
    [[nodiscard]] godot::StringName get_help_topic_id() const { return help_topic_id_; }

    /**
     * @brief Produces a non-destructive merged copy where `p_override` keys take precedence.
     * @param p_override Optional higher-priority profile (user or workflow override).
     * @return Newly instantiated merged `SmartToolProfile`.
     */
    [[nodiscard]] godot::Ref<SmartToolProfile> merged_with(const godot::Ref<SmartToolProfile> &p_override) const;
};

} // namespace ideam::godot_ext
