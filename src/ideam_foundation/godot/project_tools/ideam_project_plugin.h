#pragma once

/**
 * @file ideam_project_plugin.h
 * @brief EditorPlugin entry point for Ideam Project Tools and Central Plugin Dependency Lifecycle.
 *
 * Responsibilities:
 * - Announces `IdeamProjectTools` active in `res://.ideam_registry.cfg`.
 * - Registers `ProjectBlueprintEditor` Tier 1 controls and `IdeamProjectTools` descriptor in `ToolRegistry`.
 * - Exposes `Ideam/Project Workspace` and `Ideam/Audit Plugin Dependencies` under `Project -> Tools`.
 * - Observes `SceneTree` `node_added` / `node_removed` events for companion `IdeamEditorPlugin`
 *   lifecycle changes, validates against `PluginDependencyManifest`, emits cascade warning signals,
 *   and displays confirmation dialogs for missing prerequisites or broken active dependents (Section 3.4).
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must run on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/editor/ideam_link_inspector_plugin.h"
#include "godot/primitives/editor/palette_budget_resource_inspector.h"
#include "godot/project_tools/plugin_dependency_manifest.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief EditorPlugin coordinating Project Tools scaffolding and Ideam plugin dependency cascades.
 */
class IDEAM_FOUNDATION_API IdeamProjectPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamProjectPlugin, IdeamEditorPlugin)

private:
    enum class PendingCascadeAction : uint8_t {
        NONE    = 0,
        ENABLE  = 1,
        DISABLE = 2
    };

    static IdeamProjectPlugin *singleton_;

    uint64_t cascade_dialog_id_             = 0u;
    bool handling_cascade_                  = false;
    PendingCascadeAction pending_action_    = PendingCascadeAction::NONE;
    godot::StringName pending_target_plugin_;
    godot::Ref<IdeamLinkInspectorPlugin> link_inspector_plugin_;
    godot::Ref<PaletteBudgetResourceInspector> palette_budget_inspector_plugin_;

    [[nodiscard]] godot::StringName _resolve_plugin_id_for_node(godot::Node *p_node) const;
    [[nodiscard]] godot::PackedStringArray _collect_active_plugin_ids(
            const godot::StringName &p_exclude_plugin = godot::StringName()) const;
    void _show_cascade_dialog(
            const godot::String &p_title,
            const godot::String &p_message,
            const godot::String &p_ok_text,
            PendingCascadeAction p_action,
            const godot::StringName &p_target_plugin);

protected:
    static void _bind_methods();

public:
    IdeamProjectPlugin();
    ~IdeamProjectPlugin() override;

    void _enter_tree() override;
    void _exit_tree() override;

    /** @brief Opens or focuses the shared `ProjectWorkspace` and discovers active blueprints. */
    void open_project_workspace();
    /** @brief Audits active Ideam plugins against `PluginDependencyManifest` and displays a report dialog. */
    void open_dependency_audit_dialog();

    /** @brief Returns the shared `PluginDependencyManifest` owned by `IdeamProjectContributionRegistry`. */
    [[nodiscard]] godot::Ref<PluginDependencyManifest> get_dependency_manifest() const;

    /**
     * @brief Evaluates missing required/optional prerequisites if `p_plugin_id` is enabled.
     * @param p_plugin_id Plugin identifier to check.
     * @return Cascade plan `Dictionary` from `PluginDependencyManifest::plan_enable_cascade()`.
     */
    [[nodiscard]] godot::Dictionary check_enable_cascade(const godot::StringName &p_plugin_id) const;

    /**
     * @brief Evaluates active downstream dependents impacted if `p_plugin_id` is disabled.
     * @param p_plugin_id Plugin identifier to check.
     * @return Cascade plan `Dictionary` from `PluginDependencyManifest::plan_disable_cascade()`.
     */
    [[nodiscard]] godot::Dictionary check_disable_cascade(const godot::StringName &p_plugin_id) const;

    /**
     * @brief Audits all currently active plugins for missing required prerequisites.
     * @return Audit report `Dictionary` from `PluginDependencyManifest::audit_active_plugins()`.
     */
    [[nodiscard]] godot::Dictionary audit_ecosystem_dependencies() const;

    /**
     * @brief Checks enable prerequisites for `p_plugin_id` and optionally cascade-enables mapped dependencies.
     * @param p_plugin_id Target plugin ID.
     * @param p_auto_enable_dependencies When `true`, enables missing required addons mapped to `plugin.cfg` paths.
     * @return Cascade plan `Dictionary`.
     */
    godot::Dictionary request_enable_plugin_with_cascade(
            const godot::StringName &p_plugin_id,
            bool p_auto_enable_dependencies = false);

    /**
     * @brief Checks downstream dependents of `p_plugin_id` and optionally cascade-disables mapped dependents.
     * @param p_plugin_id Target plugin ID.
     * @param p_auto_disable_dependents When `true`, disables affected active addons mapped to `plugin.cfg` paths.
     * @return Cascade plan `Dictionary`.
     */
    godot::Dictionary request_disable_plugin_with_cascade(
            const godot::StringName &p_plugin_id,
            bool p_auto_disable_dependents = false);

    void _on_tree_node_added(godot::Node *p_node);
    void _on_tree_node_removed(godot::Node *p_node);
    void _on_cascade_dialog_confirmed();

    /** @brief Returns the active `IdeamProjectPlugin` singleton instance, or `nullptr`. */
    static IdeamProjectPlugin *get_singleton() { return singleton_; }

    /** @brief Returns the active `EditorUndoRedoManager` from the singleton `IdeamProjectPlugin`. */
    static godot::EditorUndoRedoManager *get_static_undo_redo();
    /** @brief Instantiates an `IdeamUndoRedo` wrapper wired to `get_static_undo_redo()`. */
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
