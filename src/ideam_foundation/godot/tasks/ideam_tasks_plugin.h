#pragma once

/**
 * @file ideam_tasks_plugin.h
 * @brief EditorPlugin managing `IdeamTaskRegistry` manifests, `TaskGraphInspector`, and task tools.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"

#include <godot_cpp/classes/editor_inspector_plugin.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/ref.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief EditorPlugin coordinating DOD Task Graph inspectors, manifest baking, and companion plugin discovery.
 */
class IDEAM_FOUNDATION_API IdeamTasksPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamTasksPlugin, IdeamEditorPlugin)

private:
    static IdeamTasksPlugin* singleton;

    static constexpr std::string_view TASKS_SETTINGS_PATH =
            "res://addons/ideam_foundation/resources/project_tasks_settings.res";

    godot::Ref<godot::EditorInspectorPlugin> task_inspector;
    bool manifest_valid = false;

    void _check_manifest_and_setup();
    void _discover_active_companion_plugins(godot::Node* p_root);
    void _try_mount_companion_plugin(godot::Node* p_node);
    void _try_unmount_companion_plugin(godot::Node* p_node);

protected:
    static void _bind_methods();

public:
    IdeamTasksPlugin();
    ~IdeamTasksPlugin() override;

    /** @brief Returns the active `IdeamTasksPlugin` singleton instance, or `nullptr`. */
    [[nodiscard]] static IdeamTasksPlugin* get_singleton() { return singleton; }

    /** @brief Registers task inspectors, domain discovery hooks, and `ToolRegistry` descriptors. */
    void _enter_tree() override;
    /** @brief Unregisters task inspectors, tool menu actions, and ecosystem registrations. */
    void _exit_tree() override;

    /** @brief Re-evaluates active domain manifests after a registry manifest update. */
    void _on_manifest_updated();
    /** @brief Probes newly added SceneTree nodes for companion task domain plugins. */
    void _on_tree_node_added(godot::Node* p_node);
    /** @brief Deactivates companion task domain packs when their plugin nodes exit the tree. */
    void _on_tree_node_removed(godot::Node* p_node);

    /** @brief Returns the active `EditorUndoRedoManager` from `IdeamTasksPlugin`, or `nullptr`. */
    [[nodiscard]] static godot::EditorUndoRedoManager* undo_redo();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
