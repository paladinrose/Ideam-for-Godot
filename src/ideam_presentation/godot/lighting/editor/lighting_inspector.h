#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file lighting_inspector.h
 * @brief `IdeamEditorInspectorPlugin` surfacing quick actions and telemetry for
 *        `LightSource3D`, `LightFlickerProfileResource`, `LightmapSwapper`,
 *        `LightProbeGrid3D`, `DataOrientedLighting`, `Light3D`, and `LightmapGI`.
 *
 * Resolves `EditorUndoRedoManager *` through `ToolRegistry::find_service(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID)`
 * with zero dependency on `ideam_lighting_plugin.h`, and tracks inspected objects safely via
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
 * @brief Editor inspector plugin for IdeamLighting runtime nodes, resources, and Godot lights.
 */
class IDEAM_PRESENTATION_API LightingInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(LightingInspector, IdeamEditorInspectorPlugin)

private:
    godot::ObjectID current_object_id_;
    godot::ObjectID summary_label_id_;

protected:
    static void _bind_methods();

public:
    LightingInspector() = default;
    ~LightingInspector() override = default;

    [[nodiscard]] godot::EditorUndoRedoManager *get_undo_redo() const override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;

    void _on_toggle_lit_pressed();
    void _on_gather_materials_pressed();
    void _on_cycle_lightmap_state_pressed();
    void _on_rebake_probes_pressed();
    void _on_step_coordinator_pressed();
    void _on_help_pressed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
