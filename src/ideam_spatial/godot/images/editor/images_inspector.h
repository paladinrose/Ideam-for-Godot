#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file images_inspector.h
 * @brief `IdeamEditorInspectorPlugin` for `ImageProcessingAssetResource`,
 *        `ImagePipelineStepResource`, `Image`, and `Texture2D`.
 *
 * Resolves `EditorUndoRedoManager *` through `ToolRegistry::find_service(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID)`
 * with zero dependency on `ideam_images_plugin.h`, and tracks inspected objects safely via
 * `godot::ObjectID`.
 *
 * @note Thread-safety: EditorInspectorPlugin callbacks run exclusively on the Godot editor main thread.
 */

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/core/object_id.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor inspector plugin surfacing Image Processor launch, Materializer export, and help controls.
 */
class IDEAM_SPATIAL_API ImagesInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(ImagesInspector, IdeamEditorInspectorPlugin)

private:
    godot::ObjectID current_object_id_;
    godot::ObjectID summary_label_id_;

protected:
    static void _bind_methods();

public:
    ImagesInspector() = default;
    ~ImagesInspector() override = default;

    [[nodiscard]] godot::EditorUndoRedoManager *get_undo_redo() const override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;

    void _on_open_in_workspace_pressed();
    void _on_export_for_materializer_pressed();
    void _on_help_pressed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
