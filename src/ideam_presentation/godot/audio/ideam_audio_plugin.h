#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file ideam_audio_plugin.h
 * @brief Editor plugin entry point for `IdeamAudio` (`IdeamAudioPlugin`).
 *
 * Publishes `"ideam.audio.coordinator"` and `EditorUndoRedoManager` hooks into
 * `ToolRegistry`, registers `ToolDescriptor` entries for `AudioStreamManager`,
 * `SpatialAudioEmitter3D`, `AudioOccluderMesh3D`, and `DataOrientedAudio`, marks
 * `"IdeamAudio"` active in the ecosystem (for `IdeamCymatics` handshake), and
 * mounts `AudioInspector`.
 *
 * @note Thread-safety: EditorPlugin lifecycle and UI callbacks run on the Godot editor main thread.
 */

#include "export.h"
#include "godot/audio/editor/audio_inspector.h"
#include "godot/editor/ideam_editor_plugin.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Godot `EditorPlugin` managing `IdeamAudio` inspector, tool descriptors, and ecosystem hooks.
 */
class IDEAM_PRESENTATION_API IdeamAudioPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamAudioPlugin, IdeamEditorPlugin)

private:
    static IdeamAudioPlugin *singleton;

    static constexpr std::string_view AUDIO_SETTINGS_PATH =
        "res://addons/ideam_presentation/resources/project_audio_settings.res";
    static constexpr const char *AUDIO_COORDINATOR_SERVICE = "ideam.audio.coordinator";

    godot::Ref<AudioInspector> audio_inspector_;

    void _register_tools_and_services();
    void _unregister_tools_and_services();

protected:
    static void _bind_methods();

public:
    IdeamAudioPlugin();
    ~IdeamAudioPlugin() override;

    [[nodiscard]] static IdeamAudioPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    [[nodiscard]] godot::StringName get_plugin_domain_name() const { return godot::StringName("IdeamAudio"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }
    [[nodiscard]] bool is_cymatics_handshake_available() const;
    [[nodiscard]] bool is_mesh_occlusion_hook_available() const;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
