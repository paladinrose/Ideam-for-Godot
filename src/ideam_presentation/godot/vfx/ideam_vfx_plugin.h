#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file ideam_vfx_plugin.h
 * @brief Editor plugin entry point for `IdeamVFX` (`IdeamVfxPlugin`).
 *
 * Publishes `"ideam.vfx.coordinator"` and `EditorUndoRedoManager` hooks into
 * `ToolRegistry`, registers `ToolDescriptor` entries for `VfxParticleEmitter3D`,
 * `VfxFieldVolume3D`, `VfxTrailRibbon3D`, and `DataOrientedVFX`, and mounts
 * `VfxInspector`.
 *
 * @note Thread-safety: EditorPlugin lifecycle and UI callbacks run on the Godot editor main thread.
 */

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/vfx/editor/vfx_inspector.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Godot `EditorPlugin` managing `IdeamVFX` inspector, tool descriptors, and services.
 */
class IDEAM_PRESENTATION_API IdeamVfxPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamVfxPlugin, IdeamEditorPlugin)

private:
    static IdeamVfxPlugin *singleton;

    static constexpr std::string_view VFX_SETTINGS_PATH =
        "res://addons/ideam_presentation/resources/project_vfx_settings.res";
    static constexpr const char *VFX_COORDINATOR_SERVICE = "ideam.vfx.coordinator";

    godot::Ref<VfxInspector> vfx_inspector_;

    void _register_tools_and_services();
    void _unregister_tools_and_services();

protected:
    static void _bind_methods();

public:
    IdeamVfxPlugin();
    ~IdeamVfxPlugin() override;

    [[nodiscard]] static IdeamVfxPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    [[nodiscard]] godot::StringName get_plugin_domain_name() const { return godot::StringName("IdeamVFX"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
