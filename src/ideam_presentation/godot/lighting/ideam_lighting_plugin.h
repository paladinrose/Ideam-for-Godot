#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file ideam_lighting_plugin.h
 * @brief Editor plugin entry point for `IdeamLighting` (`IdeamLightingPlugin`).
 *
 * Publishes `"ideam.lighting.coordinator"` and `EditorUndoRedoManager` hooks into
 * `ToolRegistry`, registers `ToolDescriptor` entries for `LightSource3D`,
 * `LightmapSwapper`, `LightProbeGrid3D`, and `DataOrientedLighting`, and mounts
 * `LightingInspector`.
 *
 * @note Thread-safety: EditorPlugin lifecycle and UI callbacks run on the Godot editor main thread.
 */

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/lighting/editor/lighting_inspector.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Godot `EditorPlugin` managing `IdeamLighting` inspector, tool descriptors, and services.
 */
class IDEAM_PRESENTATION_API IdeamLightingPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamLightingPlugin, IdeamEditorPlugin)

private:
    static IdeamLightingPlugin *singleton;

    static constexpr std::string_view LIGHTING_SETTINGS_PATH =
        "res://addons/ideam_presentation/resources/project_lighting_settings.res";
    static constexpr const char *LIGHTING_COORDINATOR_SERVICE = "ideam.lighting.coordinator";

    godot::Ref<LightingInspector> lighting_inspector_;

    void _register_tools_and_services();
    void _unregister_tools_and_services();

protected:
    static void _bind_methods();

public:
    IdeamLightingPlugin();
    ~IdeamLightingPlugin() override;

    [[nodiscard]] static IdeamLightingPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    [[nodiscard]] godot::StringName get_plugin_domain_name() const { return godot::StringName("IdeamLighting"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
