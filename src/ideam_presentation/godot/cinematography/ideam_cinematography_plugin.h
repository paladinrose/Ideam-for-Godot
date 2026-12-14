#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file ideam_cinematography_plugin.h
 * @brief Editor plugin entry point for `IdeamCinematography` (`IdeamCinematographyPlugin`).
 *
 * Publishes `"ideam.cinematography.coordinator"` and `EditorUndoRedoManager` hooks into
 * `ToolRegistry`, registers `ToolDescriptor` entries for `ShadowNode3D`,
 * `LayeredCameraRig3D`, `CameraRig3D`, and `DataOrientedCinematography`, and mounts
 * `CinematographyInspector`.
 *
 * @note Thread-safety: EditorPlugin lifecycle and UI callbacks run on the Godot editor main thread.
 */

#include "export.h"
#include "godot/cinematography/editor/cinematography_inspector.h"
#include "godot/editor/ideam_editor_plugin.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Godot `EditorPlugin` managing `IdeamCinematography` inspector, tool descriptors, and services.
 */
class IDEAM_PRESENTATION_API IdeamCinematographyPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamCinematographyPlugin, IdeamEditorPlugin)

private:
    static IdeamCinematographyPlugin *singleton;

    static constexpr std::string_view CINEMATOGRAPHY_SETTINGS_PATH =
        "res://addons/ideam_presentation/resources/project_cinematography_settings.res";
    static constexpr const char *CINEMATOGRAPHY_COORDINATOR_SERVICE = "ideam.cinematography.coordinator";

    godot::Ref<CinematographyInspector> cinematography_inspector_;

    void _register_tools_and_services();
    void _unregister_tools_and_services();

protected:
    static void _bind_methods();

public:
    IdeamCinematographyPlugin();
    ~IdeamCinematographyPlugin() override;

    [[nodiscard]] static IdeamCinematographyPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    [[nodiscard]] godot::StringName get_plugin_domain_name() const { return godot::StringName("IdeamCinematography"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
