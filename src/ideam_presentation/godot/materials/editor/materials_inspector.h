#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file materials_inspector.h
 * @brief `IdeamEditorInspectorPlugin` surfacing quick actions and telemetry for
 *        `MaterialFX`, `MaterialEffectResource`, `MaterialStyle3DResource`,
 *        `MaterialThemeResource`, `DataOrientedMaterials`, and `Material`.
 *
 * Resolves `EditorUndoRedoManager *` through `ToolRegistry::find_service(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID)`
 * with zero dependency on `ideam_materials_plugin.h`, and tracks inspected objects safely via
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
 * @brief Editor inspector plugin for IdeamMaterials runtime nodes, themes, and Godot materials.
 */
class IDEAM_PRESENTATION_API MaterialsInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(MaterialsInspector, IdeamEditorInspectorPlugin)

private:
    godot::ObjectID current_object_id_;
    godot::ObjectID summary_label_id_;

protected:
    static void _bind_methods();

public:
    MaterialsInspector() = default;
    ~MaterialsInspector() override = default;

    [[nodiscard]] godot::EditorUndoRedoManager *get_undo_redo() const override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;

    void _on_open_materializer_pressed();
    void _on_evaluate_fx_pressed();
    void _on_reset_fx_pressed();
    void _on_help_pressed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
