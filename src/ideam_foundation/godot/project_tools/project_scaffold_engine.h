#pragma once

/**
 * @file project_scaffold_engine.h
 * @brief Headless compilation, dry-run validation, and topological scaffolding engine for Ideam Project Tools.
 *
 * UI-agnostic (`godot::RefCounted`), allowing runtime, editor, workflow, and AI agent layers to:
 * - Discover active plugin contributions from `IdeamProjectContributionRegistry` and `res://.ideam_registry.cfg`.
 * - Compile deduplicated folder/script/resource/scene/setting plans.
 * - Run non-destructive validation diagnostics (`PROJECT_DIAG_INFO`, `PROJECT_DIAG_WARNING`, `PROJECT_DIAG_ERROR`).
 * - Execute blueprints in topological order and emit structured receipt dictionaries.
 *
 * @note Thread-safety: Interacts with Godot `ClassDB`, `FileAccess`, `ResourceLoader`, `ResourceSaver`,
 *       and `ProjectSettings`; call on the Godot main thread.
 */

#include "export.h"
#include "godot/project_tools/project_blueprint_resource.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Diagnostic severity emitted by `ProjectScaffoldEngine::validate_blueprint()` and `execute_blueprint()`.
 */
enum ProjectDiagnosticSeverity : int32_t {
    PROJECT_DIAG_INFO    = 0, ///< Informational note (e.g., folder already exists).
    PROJECT_DIAG_WARNING = 1, ///< Non-blocking warning (e.g., existing file skipped without overwrite).
    PROJECT_DIAG_ERROR   = 2  ///< Blocking error preventing execution.
};

/**
 * @brief Headless blueprint discovery, dry-run validation, and project-scaffolding executor.
 */
class IDEAM_FOUNDATION_API ProjectScaffoldEngine : public godot::RefCounted {
    GDCLASS(ProjectScaffoldEngine, godot::RefCounted)

public:
    /** @brief Resolves and simplifies `p_relative` beneath `p_root` (`res://` or `user://`). */
    static godot::String normalize_res_path(const godot::String &p_root, const godot::String &p_relative);
    /** @brief Sanitizes a file stem by replacing spaces and path separators with underscores. */
    static godot::String sanitize_filename(const godot::String &p_name);
    /** @brief Returns `true` if `p_class_name` is an instantiable `ClassDB` or global script class. */
    static bool is_class_instantiable(const godot::String &p_class_name, const godot::String &p_required_base = "");
    /** @brief Resolves the `res://` script path for a global `class_name` from `ProjectSettings`. */
    static godot::String find_global_script_path(const godot::String &p_class_name);

private:
    static godot::Dictionary _make_diagnostic(
            ProjectDiagnosticSeverity p_severity,
            const godot::String &p_code,
            const godot::String &p_target_path,
            const godot::String &p_message,
            const godot::String &p_suggested_fix = "");

    static godot::String _resolve_script_template_text(
            const godot::String &p_base_class,
            const godot::String &p_template_name);

    static godot::String _synthesize_default_gdscript(
            const godot::String &p_base_class,
            const godot::String &p_class_name);

    static godot::Object *_instantiate_class_or_script(
            const godot::String &p_class_name,
            bool p_use_generated_script,
            const godot::String &p_generated_script_key,
            const godot::Dictionary &p_generated_scripts);

    static void _apply_properties(
            godot::Object *p_target,
            const godot::Dictionary &p_properties,
            const godot::Dictionary &p_generated_resources);

    static godot::Node *_build_scene_node_recursive(
            const godot::Ref<ProjectSceneNodeSpec> &p_spec,
            godot::Node *p_owner_root,
            const godot::Dictionary &p_generated_scripts,
            const godot::Dictionary &p_generated_resources,
            godot::Array &r_diagnostics);

protected:
    static void _bind_methods();

public:
    ProjectScaffoldEngine() = default;
    ~ProjectScaffoldEngine() override = default;

    /**
     * @brief Discovers active contributions from `IdeamProjectContributionRegistry` and `res://.ideam_registry.cfg`.
     * @param p_project_root Target `res://` or `user://` root assigned to the assembled blueprint.
     * @return Ready-to-validate `ProjectBlueprintResource`.
     */
    [[nodiscard]] godot::Ref<ProjectBlueprintResource> discover_active_blueprint(
            const godot::String &p_project_root = "res://") const;

    /**
     * @brief Merges enabled blueprint modules and optional overlay into a deduplicated plan `Dictionary`.
     * @param p_blueprint Source blueprint resource.
     * @param p_overlay Optional Tier 3 profile overlay manifest.
     * @return Plan dictionary `{ project_root, folders, scripts, resources, scenes, setting_patches }`.
     */
    [[nodiscard]] godot::Dictionary compile_plan(
            const godot::Ref<ProjectBlueprintResource> &p_blueprint,
            const godot::Ref<ProjectModuleManifest> &p_overlay = godot::Ref<ProjectModuleManifest>()) const;

    /**
     * @brief Runs non-destructive dry-run validation over `p_blueprint`.
     * @param p_blueprint Blueprint to validate.
     * @param p_allow_overwrite When `true`, existing target files do not emit overwrite warnings.
     * @return Validation result `{ valid, error_count, warning_count, diagnostics, summary }`.
     */
    [[nodiscard]] godot::Dictionary validate_blueprint(
            const godot::Ref<ProjectBlueprintResource> &p_blueprint,
            bool p_allow_overwrite = false) const;

    /**
     * @brief Executes `p_blueprint` in topological order (folders -> scripts -> resources -> scenes -> settings -> hooks).
     * @param p_blueprint Blueprint to materialize on disk.
     * @param p_allow_overwrite When `true`, existing scripts, resources, and scenes are overwritten.
     * @return Structured receipt `{ success, project_root, created_folders, created_scripts, created_resources, created_scenes, owner_workspaces, diagnostics }`.
     */
    [[nodiscard]] godot::Dictionary execute_blueprint(
            const godot::Ref<ProjectBlueprintResource> &p_blueprint,
            bool p_allow_overwrite = false);
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ProjectDiagnosticSeverity);
