#pragma once

/**
 * @file ideam_graphs_plugin.h
 * @brief EditorPlugin registering `IdeamGraphInspector`, shared `GraphComposer` window, and tool metadata.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"

#include <godot_cpp/classes/editor_inspector_plugin.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/window.hpp>

#include <cstdint>
#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief EditorPlugin managing DOD graph authoring inspectors and the shared `GraphComposer` host window.
 */
class IDEAM_FOUNDATION_API IdeamGraphsPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamGraphsPlugin, IdeamEditorPlugin)

private:
    static IdeamGraphsPlugin* singleton;

    static constexpr std::string_view GRAPHS_SETTINGS_PATH =
            "res://addons/ideam_foundation/resources/project_graphs_settings.res";

    godot::Ref<godot::EditorInspectorPlugin> graph_inspector;
    uint64_t graph_composer_window_id_ = 0u;

protected:
    static void _bind_methods();

public:
    IdeamGraphsPlugin();
    ~IdeamGraphsPlugin() override;

    /** @brief Registers `IdeamGraphInspector`, ecosystem settings, and `ToolRegistry` descriptors. */
    void _enter_tree() override;
    /** @brief Unregisters `IdeamGraphInspector`, tears down the shared composer window, and cleans up tool state. */
    void _exit_tree() override;

    /** @brief Hides the shared `GraphComposer` window when the user clicks close. */
    void _on_composer_window_closed();

    /** @brief Returns the active `EditorUndoRedoManager` from the singleton `IdeamGraphsPlugin`, or `nullptr`. */
    [[nodiscard]] static godot::EditorUndoRedoManager* undo_redo();

    /** @brief Returns (lazily creating if needed) the shared editor `GraphComposer` window. */
    [[nodiscard]] static godot::Window* get_shared_composer_window();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
