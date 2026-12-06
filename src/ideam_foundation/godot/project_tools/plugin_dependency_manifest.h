#pragma once

/**
 * @file plugin_dependency_manifest.h
 * @brief Central Plugin Dependency Manifest and cascade planner for the Ideam ecosystem.
 *
 * Bridges Godot `Resource` configuration (`PluginDependencyEntry` / `PluginDependencyManifest`)
 * with the pure C++26 DOD solver in `core/project_tools/plugin_dependency_graph.h` to compute:
 * - Topological plugin enable order across Tiers 0–3.
 * - Enable-time missing prerequisite warnings and cascade enable plans.
 * - Disable-time downstream dependent warnings and safe reverse-topological disable plans.
 * - Full active-ecosystem dependency audits.
 *
 * @note Thread-safety: Godot `Resource` subclasses; access on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Metadata record describing one Ideam plugin's pack membership and dependency edges.
 */
class IDEAM_FOUNDATION_API PluginDependencyEntry : public godot::Resource {
    GDCLASS(PluginDependencyEntry, godot::Resource)

private:
    godot::StringName plugin_id_;
    godot::String display_name_;
    godot::StringName editor_plugin_class_;
    godot::StringName pack_id_ = godot::StringName("ideam_foundation");
    int32_t tier_              = 0;
    godot::String addon_cfg_path_;
    godot::PackedStringArray required_dependencies_;
    godot::PackedStringArray optional_dependencies_;

protected:
    static void _bind_methods();

public:
    PluginDependencyEntry() = default;
    ~PluginDependencyEntry() override = default;

    /** @brief Sets the canonical ecosystem plugin ID (e.g. `"IdeamSplines"`). */
    void set_plugin_id(const godot::StringName &p_id) { plugin_id_ = p_id; emit_changed(); }
    /** @brief Returns the canonical ecosystem plugin ID. */
    [[nodiscard]] godot::StringName get_plugin_id() const { return plugin_id_; }

    /** @brief Sets the human-readable plugin display name. */
    void set_display_name(const godot::String &p_name) { display_name_ = p_name; emit_changed(); }
    /** @brief Returns the human-readable plugin display name. */
    [[nodiscard]] godot::String get_display_name() const { return display_name_; }

    /** @brief Sets the Godot `EditorPlugin` class name associated with this plugin. */
    void set_editor_plugin_class(const godot::StringName &p_class_name) {
        editor_plugin_class_ = p_class_name;
        emit_changed();
    }
    /** @brief Returns the associated `EditorPlugin` class name. */
    [[nodiscard]] godot::StringName get_editor_plugin_class() const { return editor_plugin_class_; }

    /** @brief Sets the owning GDExtension pack identifier (e.g. `"ideam_spatial"`). */
    void set_pack_id(const godot::StringName &p_pack_id) { pack_id_ = p_pack_id; emit_changed(); }
    /** @brief Returns the owning GDExtension pack identifier. */
    [[nodiscard]] godot::StringName get_pack_id() const { return pack_id_; }

    /** @brief Sets the architectural pack tier (`0`–`3`). */
    void set_tier(int32_t p_tier) { tier_ = p_tier; emit_changed(); }
    /** @brief Returns the architectural pack tier (`0`–`3`). */
    [[nodiscard]] int32_t get_tier() const noexcept { return tier_; }

    /** @brief Sets the optional `res://addons/.../plugin.cfg` path for Godot plugin toggling. */
    void set_addon_cfg_path(const godot::String &p_path) { addon_cfg_path_ = p_path; emit_changed(); }
    /** @brief Returns the optional `plugin.cfg` path. */
    [[nodiscard]] godot::String get_addon_cfg_path() const { return addon_cfg_path_; }

    /** @brief Sets required prerequisite plugin IDs. */
    void set_required_dependencies(const godot::PackedStringArray &p_deps) {
        required_dependencies_ = p_deps;
        emit_changed();
    }
    /** @brief Returns required prerequisite plugin IDs. */
    [[nodiscard]] godot::PackedStringArray get_required_dependencies() const { return required_dependencies_; }

    /** @brief Sets optional soft-hook plugin IDs. */
    void set_optional_dependencies(const godot::PackedStringArray &p_deps) {
        optional_dependencies_ = p_deps;
        emit_changed();
    }
    /** @brief Returns optional soft-hook plugin IDs. */
    [[nodiscard]] godot::PackedStringArray get_optional_dependencies() const { return optional_dependencies_; }

    /** @brief Serializes this entry into a portable `Dictionary`. */
    [[nodiscard]] godot::Dictionary to_dictionary() const;
    /** @brief Reconstructs a `PluginDependencyEntry` from a `Dictionary`. */
    static godot::Ref<PluginDependencyEntry> from_dictionary(const godot::Dictionary &p_dict);
};

/**
 * @brief Central manifest of Ideam plugin dependencies providing topological ordering and cascade plans.
 */
class IDEAM_FOUNDATION_API PluginDependencyManifest : public godot::Resource {
    GDCLASS(PluginDependencyManifest, godot::Resource)

private:
    godot::TypedArray<PluginDependencyEntry> entries_;

protected:
    static void _bind_methods();

public:
    PluginDependencyManifest() = default;
    ~PluginDependencyManifest() override = default;

    /** @brief Replaces the list of registered `PluginDependencyEntry` records. */
    void set_entries(const godot::TypedArray<PluginDependencyEntry> &p_entries) {
        entries_ = p_entries;
        emit_changed();
    }
    /** @brief Returns all `PluginDependencyEntry` records in this manifest. */
    [[nodiscard]] godot::TypedArray<PluginDependencyEntry> get_entries() const { return entries_; }

    /** @brief Registers or replaces (by `plugin_id`) a `PluginDependencyEntry`. */
    void register_entry(const godot::Ref<PluginDependencyEntry> &p_entry);
    /** @brief Unregisters the entry matching `p_plugin_id` if present. */
    void unregister_entry(const godot::StringName &p_plugin_id);

    /** @brief Finds a `PluginDependencyEntry` by `plugin_id`, or returns null. */
    [[nodiscard]] godot::Ref<PluginDependencyEntry> find_entry(const godot::StringName &p_plugin_id) const;
    /** @brief Finds a `PluginDependencyEntry` by `editor_plugin_class`, or returns null. */
    [[nodiscard]] godot::Ref<PluginDependencyEntry> find_entry_by_editor_class(
            const godot::StringName &p_class_name) const;

    /** @brief Returns all registered plugin IDs in insertion order. */
    [[nodiscard]] godot::PackedStringArray get_all_plugin_ids() const;
    /** @brief Returns all registered plugin IDs sorted in topological dependency order. */
    [[nodiscard]] godot::PackedStringArray get_topological_enable_order() const;

    /**
     * @brief Computes missing prerequisites and topological enable order when activating `p_plugin_id`.
     * @param p_plugin_id Target plugin being enabled.
     * @param p_active_plugins Currently active plugin IDs.
     * @return Plan dictionary `{ plugin_id, missing_required, missing_optional, enable_order, has_warnings, warning_message }`.
     */
    [[nodiscard]] godot::Dictionary plan_enable_cascade(
            const godot::StringName &p_plugin_id,
            const godot::PackedStringArray &p_active_plugins) const;

    /**
     * @brief Computes active downstream dependents impacted when disabling `p_plugin_id`.
     * @param p_plugin_id Target plugin being disabled.
     * @param p_active_plugins Currently active plugin IDs.
     * @return Plan dictionary `{ plugin_id, affected_dependents, soft_dependents, has_warnings, warning_message }`.
     */
    [[nodiscard]] godot::Dictionary plan_disable_cascade(
            const godot::StringName &p_plugin_id,
            const godot::PackedStringArray &p_active_plugins) const;

    /**
     * @brief Audits all active plugins for unsatisfied required dependencies.
     * @param p_active_plugins Currently active plugin IDs.
     * @return Audit dictionary `{ valid, missing_dependencies, warnings }`.
     */
    [[nodiscard]] godot::Dictionary audit_active_plugins(
            const godot::PackedStringArray &p_active_plugins) const;

    /**
     * @brief Creates a `PluginDependencyManifest` pre-populated with the canonical Ideam 6-pack DAG.
     */
    static godot::Ref<PluginDependencyManifest> create_default_manifest();
};

} // namespace ideam::godot_ext
