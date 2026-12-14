#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file audio_inspector.h
 * @brief `IdeamEditorInspectorPlugin` surfacing DOD pooling, spatial attenuation,
 *        mesh acoustic occlusion, spectrum telemetry, and quick authoring actions for
 *        `AudioStreamManager`, `SpatialAudioEmitter3D`, `AudioOccluderMesh3D`,
 *        `DataOrientedAudio`, and Godot `AudioStreamPlayer*` nodes.
 *
 * Resolves `EditorUndoRedoManager *` through `ToolRegistry::find_service(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID)`
 * with zero dependency on `ideam_audio_plugin.h`, and tracks inspected objects safely via
 * `godot::ObjectID`.
 *
 * @note Thread-safety: EditorInspectorPlugin callbacks run on the Godot editor main thread.
 */

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor inspector plugin for IdeamAudio runtime nodes and Godot audio players.
 */
class IDEAM_PRESENTATION_API AudioInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(AudioInspector, IdeamEditorInspectorPlugin)

private:
    godot::ObjectID current_object_id_;
    godot::ObjectID summary_label_id_;

protected:
    static void _bind_methods();

public:
    AudioInspector() = default;
    ~AudioInspector() override = default;

    [[nodiscard]] godot::EditorUndoRedoManager *get_undo_redo() const override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;

    void _on_stop_all_players_pressed();
    void _on_play_emitter_pressed();
    void _on_stop_emitter_pressed();
    void _on_rebuild_occluder_pressed();
    void _on_capture_spectrum_pressed();
    void _on_step_coordinator_pressed();
    void _on_help_pressed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
