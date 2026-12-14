#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file vfx_inspector.h
 * @brief `IdeamEditorInspectorPlugin` surfacing DOD particle/field/trail/streaming
 *        telemetry and quick authoring actions for `VfxParticleEmitter3D`,
 *        `VfxParticleProfileResource`, `VfxFieldVolume3D`, `VfxTrailRibbon3D`,
 *        `DataOrientedVFX`, `GPUParticles3D`, and `CPUParticles3D`.
 *
 * Resolves `EditorUndoRedoManager *` through `ToolRegistry::find_service(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID)`
 * with zero dependency on `ideam_vfx_plugin.h`, and tracks inspected objects safely via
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
 * @brief Editor inspector plugin for IdeamVFX runtime nodes, profiles, and Godot particle nodes.
 */
class IDEAM_PRESENTATION_API VfxInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(VfxInspector, IdeamEditorInspectorPlugin)

private:
    godot::ObjectID current_object_id_;
    godot::ObjectID summary_label_id_;

protected:
    static void _bind_methods();

public:
    VfxInspector() = default;
    ~VfxInspector() override = default;

    [[nodiscard]] godot::EditorUndoRedoManager *get_undo_redo() const override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;

    void _on_trigger_burst_pressed();
    void _on_clear_particles_pressed();
    void _on_fire_preset_pressed();
    void _on_smoke_preset_pressed();
    void _on_vortex_preset_pressed();
    void _on_rebuild_field_pressed();
    void _on_clear_trail_pressed();
    void _on_step_coordinator_pressed();
    void _on_help_pressed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
