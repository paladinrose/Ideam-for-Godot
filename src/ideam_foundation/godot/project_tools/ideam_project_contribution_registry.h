#pragma once

/**
 * @file ideam_project_contribution_registry.h
 * @brief Cross-DLL singleton decoupling `ProjectWorkspace` and `ProjectScaffoldEngine` from domain plugins.
 *
 * Mirrors `ToolRegistry`: domain plugins across Tiers 0–3 register programmatic
 * `ProjectModuleManifest` providers, script templates, post-generation hooks, and
 * `PluginDependencyEntry` dependency records on initialization and unregister them on teardown
 * with zero compile-time coupling.
 *
 * @note Thread-safety: Must be used on the Godot main thread. Returned raw pointers from
 *       `find_script_template()` are valid only until the next template mutation or `clear()`.
 */

#include "export.h"
#include "godot/project_tools/plugin_dependency_manifest.h"
#include "godot/project_tools/project_blueprint_resource.h"

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <functional>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Programmatic `ProjectModuleManifest` factory contributed by an active Ideam plugin.
 */
struct ProjectManifestContribution {
    godot::StringName plugin_id; ///< Unique owning plugin identifier (e.g. `"IdeamGames"`).
    godot::String display_tab;   ///< Sidebar tab label in `ProjectWorkspace` (e.g. `"Games"`).
    int32_t sort_order = 100;    ///< Ascending display priority.

    /** @brief Factory callback lazily creating or loading a `ProjectModuleManifest`. */
    std::function<godot::Ref<ProjectModuleManifest>()> build_manifest;
};

/**
 * @brief Post-generation callback invoked after `ProjectScaffoldEngine::execute_blueprint()` finishes.
 */
struct ProjectPostGenerateHook {
    godot::StringName plugin_id; ///< Owning plugin identifier.
    godot::String hook_name;     ///< Unique hook name within `plugin_id`.
    int32_t priority = 100;      ///< Execution order (lower runs earlier).

    /** @brief Callback receiving the generated project receipt `Dictionary`. */
    std::function<void(const godot::Dictionary &p_receipt)> on_project_generated;
};

/**
 * @brief Script template contribution keyed by `(base_class, template_name)`.
 */
struct ProjectScriptTemplateEntry {
    godot::StringName plugin_id;   ///< Owning plugin identifier.
    godot::StringName base_class;  ///< Target Godot/Ideam base class.
    godot::String template_name;   ///< Template identifier (e.g. `"default"`).
    godot::String source_path;     ///< Optional `res://` template file path.
    godot::String inline_content;  ///< Optional inline fallback script source.
};

/**
 * @brief Process-wide singleton collecting project-scaffolding and dependency metadata across DLL packs.
 */
class IDEAM_FOUNDATION_API IdeamProjectContributionRegistry {
private:
    std::vector<ProjectManifestContribution> manifest_contributions_;
    std::vector<ProjectPostGenerateHook> post_generate_hooks_;
    std::vector<ProjectScriptTemplateEntry> script_templates_;
    godot::Ref<PluginDependencyManifest> dependency_manifest_;

    IdeamProjectContributionRegistry() = default;

public:
    /** @brief Returns the `IdeamProjectContributionRegistry` singleton owned by `ideam_foundation`. */
    static IdeamProjectContributionRegistry &get_singleton();

    /** @brief Registers or replaces a `ProjectManifestContribution` keyed by `plugin_id`. */
    void register_manifest_contribution(ProjectManifestContribution p_contribution);
    /** @brief Registers or replaces a `ProjectPostGenerateHook` keyed by `(plugin_id, hook_name)`. */
    void register_post_generate_hook(ProjectPostGenerateHook p_hook);
    /** @brief Registers or replaces a `ProjectScriptTemplateEntry` keyed by `(base_class, template_name)`. */
    void register_script_template(ProjectScriptTemplateEntry p_entry);

    /** @brief Returns the central `PluginDependencyManifest`, lazily seeded with the canonical 6-pack DAG. */
    [[nodiscard]] godot::Ref<PluginDependencyManifest> get_dependency_manifest();
    /** @brief Registers or updates a `PluginDependencyEntry` in the central dependency manifest. */
    void register_plugin_dependency(const godot::Ref<PluginDependencyEntry> &p_entry);
    /** @brief Removes a `PluginDependencyEntry` from the central dependency manifest. */
    void unregister_plugin_dependency(const godot::StringName &p_plugin_id);

    /** @brief Unregisters all manifest, hook, and template contributions owned by `p_plugin_id`. */
    void unregister_plugin(const godot::StringName &p_plugin_id);
    /** @brief Clears all contributions and resets the cached dependency manifest on shutdown. */
    void clear();

    /** @brief Returns all registered `ProjectManifestContribution` entries sorted by `sort_order`. */
    [[nodiscard]] const std::vector<ProjectManifestContribution> &get_manifest_contributions() const noexcept {
        return manifest_contributions_;
    }

    /** @brief Returns all registered `ProjectPostGenerateHook` entries sorted by `priority`. */
    [[nodiscard]] const std::vector<ProjectPostGenerateHook> &get_post_generate_hooks() const noexcept {
        return post_generate_hooks_;
    }

    /**
     * @brief Finds the best-matching `ProjectScriptTemplateEntry` for `(p_base_class, p_template_name)`.
     * @return Pointer to the matching entry, or `nullptr` if none is registered.
     */
    [[nodiscard]] const ProjectScriptTemplateEntry *find_script_template(
            const godot::StringName &p_base_class,
            const godot::String &p_template_name = "default") const;

    /** @brief Dispatches `p_receipt` across all registered `ProjectPostGenerateHook`s in priority order. */
    void invoke_post_generate_hooks(const godot::Dictionary &p_receipt) const;
};

} // namespace ideam::godot_ext
