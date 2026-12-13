#pragma once

/**
 * @file ideam_ecology_plugin.h
 * @brief Editor-only `IdeamEditorPlugin` entry point for `IdeamEcology`
 *        (`src/ideam_worldgen/godot/ecology/`).
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/ecology/ecology_biosphere_gizmo.h"
#include "godot/ecology/editor/ecology_inspector.h"
#include "godot/editor/ideam_editor_plugin.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Editor plugin registering `EcologyInspector`, `EcologyBiosphereGizmo`,
 *        `PlanetarySystemsModeler` controls, and `IdeamEcology` task routing.
 */
class IDEAM_WORLDGEN_API IdeamEcologyPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamEcologyPlugin, IdeamEditorPlugin)

private:
    static IdeamEcologyPlugin *singleton;

    static constexpr std::string_view ECOLOGY_SETTINGS_PATH =
        "res://addons/ideam_worldgen/resources/project_ecology_settings.res";

    godot::Ref<EcologyInspector> inspector_plugin_;
    godot::Ref<EcologyBiosphereGizmo> biosphere_gizmo_;

protected:
    static void _bind_methods();

public:
    IdeamEcologyPlugin();
    ~IdeamEcologyPlugin() override;

    [[nodiscard]] static IdeamEcologyPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    /** @brief Returns `true` when `EcologyTaskHost` and `DataOrientedEcology` are registered. */
    [[nodiscard]] static bool is_tasks_handshake_available() {
        return godot::ClassDB::class_exists("EcologyTaskHost") &&
               godot::ClassDB::class_exists("DataOrientedEcology");
    }

    /** @brief Returns the active `EditorUndoRedoManager` from the plugin singleton or `ToolRegistry`. */
    [[nodiscard]] static godot::EditorUndoRedoManager *get_static_undo_redo();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
