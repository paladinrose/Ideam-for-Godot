#pragma once

/**
 * @file ideam_world_streaming_plugin.h
 * @brief Editor-only `IdeamEditorPlugin` entry point for `IdeamWorldStreaming`
 *        (`src/ideam_worldgen/godot/world_streaming/`).
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/world_streaming/editor/world_streaming_inspector.h"
#include "godot/world_streaming/world_streaming_gizmo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Editor plugin registering `WorldStreamingInspector`, `PlanetarySystemsModeler` residency
 *        controls, and `IdeamWorldStreaming` task domain routing.
 */
class IDEAM_WORLDGEN_API IdeamWorldStreamingPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamWorldStreamingPlugin, IdeamEditorPlugin)

private:
    static IdeamWorldStreamingPlugin *singleton;

    static constexpr std::string_view WORLD_STREAMING_SETTINGS_PATH =
        "res://addons/ideam_worldgen/resources/project_world_streaming_settings.res";

    godot::Ref<WorldStreamingInspector> inspector_plugin_;
    godot::Ref<WorldStreamingGizmo> streaming_gizmo_;

protected:
    static void _bind_methods();

public:
    IdeamWorldStreamingPlugin();
    ~IdeamWorldStreamingPlugin() override;

    [[nodiscard]] static IdeamWorldStreamingPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    /** @brief Returns `true` when `WorldStreamingNode` and `DataOrientedWorldStreaming` are registered. */
    [[nodiscard]] static bool is_tasks_handshake_available() {
        return godot::ClassDB::class_exists("WorldStreamingNode") &&
               godot::ClassDB::class_exists("DataOrientedWorldStreaming");
    }

    /** @brief Returns the active `EditorUndoRedoManager` from the plugin singleton or `ToolRegistry`. */
    [[nodiscard]] static godot::EditorUndoRedoManager *get_static_undo_redo();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
