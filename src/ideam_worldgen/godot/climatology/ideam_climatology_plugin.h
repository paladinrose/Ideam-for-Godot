#pragma once

/**
 * @file ideam_climatology_plugin.h
 * @brief Editor-only `IdeamEditorPlugin` entry point for `IdeamClimatology`
 *        (`src/ideam_worldgen/godot/climatology/`).
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/climatology/climatology_weather_gizmo.h"
#include "godot/climatology/editor/climatology_inspector.h"
#include "godot/editor/ideam_editor_plugin.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Editor plugin registering `ClimatologyInspector`, `ClimatologyWeatherGizmo`,
 *        `PlanetarySystemsModeler` controls, and `IdeamClimatology` task routing.
 */
class IDEAM_WORLDGEN_API IdeamClimatologyPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamClimatologyPlugin, IdeamEditorPlugin)

private:
    static IdeamClimatologyPlugin *singleton;

    static constexpr std::string_view CLIMATOLOGY_SETTINGS_PATH =
        "res://addons/ideam_worldgen/resources/project_climatology_settings.res";

    godot::Ref<ClimatologyInspector> inspector_plugin_;
    godot::Ref<ClimatologyWeatherGizmo> weather_gizmo_;

protected:
    static void _bind_methods();

public:
    IdeamClimatologyPlugin();
    ~IdeamClimatologyPlugin() override;

    [[nodiscard]] static IdeamClimatologyPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    /** @brief Returns `true` when `ClimatologyTaskHost` and `DataOrientedClimatology` are registered. */
    [[nodiscard]] static bool is_tasks_handshake_available() {
        return godot::ClassDB::class_exists("ClimatologyTaskHost") &&
               godot::ClassDB::class_exists("DataOrientedClimatology");
    }

    /** @brief Returns the active `EditorUndoRedoManager` from the plugin singleton or `ToolRegistry`. */
    [[nodiscard]] static godot::EditorUndoRedoManager *get_static_undo_redo();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
