#pragma once

/**
 * @file ideam_memory_plugin.h
 * @brief EditorPlugin registering Ideam DOD Memory inspectors, `MemoryProfiler` launcher, and tool descriptors.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"

#include <godot_cpp/classes/editor_inspector_plugin.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/ref.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief EditorPlugin managing DOD memory inspector plugins and `ToolRegistry` registrations.
 */
class IDEAM_FOUNDATION_API IdeamMemoryPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamMemoryPlugin, IdeamEditorPlugin)

private:
    static IdeamMemoryPlugin* singleton;

    static constexpr std::string_view MEMORY_SETTINGS_PATH =
            "res://addons/ideam_foundation/resources/project_memory_settings.res";

    godot::Ref<godot::EditorInspectorPlugin> memory_graph_inspector;
    godot::Ref<godot::EditorInspectorPlugin> memory_manager_inspector;

protected:
    static void _bind_methods();

public:
    IdeamMemoryPlugin();
    ~IdeamMemoryPlugin() override;

    /** @brief Registers memory inspectors, ecosystem handshake, and `ToolRegistry` entries. */
    void _enter_tree() override;
    /** @brief Unregisters memory inspectors, `ToolRegistry` entries, and spatial plugin state. */
    void _exit_tree() override;

    /** @brief Returns the active `EditorUndoRedoManager` from the singleton `IdeamMemoryPlugin`, or `nullptr`. */
    [[nodiscard]] static godot::EditorUndoRedoManager* undo_redo();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
