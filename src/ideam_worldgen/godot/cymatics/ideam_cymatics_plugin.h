#pragma once

/**
 * @file ideam_cymatics_plugin.h
 * @brief EditorPlugin entry point for `IdeamCymatics` (`src/ideam_worldgen/godot/cymatics/`).
 */

#include "export.h"

#ifdef TOOLS_ENABLED

#include "godot/cymatics/editor/cymatics_inspector.h"
#include "godot/cymatics/music_zone_gizmo.h"
#include "godot/editor/ideam_editor_plugin.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Editor-only plugin mounting `CymaticsEditorInspectorPlugin`, `MusicZoneGizmo`, and `ToolDescriptor`s.
 */
class IDEAM_WORLDGEN_API IdeamCymaticsPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamCymaticsPlugin, IdeamEditorPlugin)

private:
    static constexpr std::string_view CYMATICS_SETTINGS_PATH =
        "res://addons/ideam_worldgen/resources/project_cymatics_settings.res";

    godot::Ref<CymaticsEditorInspectorPlugin> inspector_plugin_;
    godot::Ref<MusicZoneGizmo> music_zone_gizmo_;

protected:
    static void _bind_methods();

public:
    IdeamCymaticsPlugin()           = default;
    ~IdeamCymaticsPlugin() override = default;

    void _enter_tree() override;
    void _exit_tree() override;

    [[nodiscard]] godot::StringName get_plugin_domain_name() const {
        return godot::StringName("IdeamCymatics");
    }

    /** @brief Returns `true` when `IdeamAudio` or its neutral `ToolRegistry` service hook is active. */
    [[nodiscard]] bool is_audio_handshake_available() const;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
