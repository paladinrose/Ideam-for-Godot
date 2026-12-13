#pragma once

/**
 * @file ideam_geomorphology_plugin.h
 * @brief Editor-only `IdeamEditorPlugin` entry point for `IdeamGeomorphology`
 *        (`src/ideam_worldgen/godot/geomorphology/`).
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/geomorphology/editor/geomorphology_inspector.h"
#include "godot/geomorphology/geomorphology_terrain_gizmo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Editor plugin registering `GeomorphologyInspector`, `GeomorphologyTerrainGizmo`,
 *        `PlanetarySystemsModeler` controls, and `IdeamGeomorphology` task routing.
 */
class IDEAM_WORLDGEN_API IdeamGeomorphologyPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamGeomorphologyPlugin, IdeamEditorPlugin)

private:
    static IdeamGeomorphologyPlugin *singleton;

    static constexpr std::string_view GEOMORPHOLOGY_SETTINGS_PATH =
        "res://addons/ideam_worldgen/resources/project_geomorphology_settings.res";

    godot::Ref<GeomorphologyInspector> inspector_plugin_;
    godot::Ref<GeomorphologyTerrainGizmo> terrain_gizmo_;

protected:
    static void _bind_methods();

public:
    IdeamGeomorphologyPlugin();
    ~IdeamGeomorphologyPlugin() override;

    [[nodiscard]] static IdeamGeomorphologyPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    /** @brief Returns `true` when `GeomorphologyTaskHost` and `DataOrientedGeomorphology` are registered. */
    [[nodiscard]] static bool is_tasks_handshake_available() {
        return godot::ClassDB::class_exists("GeomorphologyTaskHost") &&
               godot::ClassDB::class_exists("DataOrientedGeomorphology");
    }

    /** @brief Returns the active `EditorUndoRedoManager` from the plugin singleton or `ToolRegistry`. */
    [[nodiscard]] static godot::EditorUndoRedoManager *get_static_undo_redo();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
