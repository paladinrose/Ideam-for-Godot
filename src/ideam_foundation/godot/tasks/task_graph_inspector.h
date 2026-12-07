#pragma once

/**
 * @file task_graph_inspector.h
 * @brief EditorInspectorPlugin injecting an "Edit Task Graph" launcher for `TaskGraphResource` assets.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/classes/object.hpp>

namespace ideam::godot_ext {

/**
 * @brief Inspector plugin adding graph composer launch actions to `TaskGraphResource` properties.
 */
class IDEAM_FOUNDATION_API TaskGraphInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(TaskGraphInspector, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods();
    void _on_edit_graph_pressed(godot::Object* p_object);

public:
    TaskGraphInspector() = default;
    ~TaskGraphInspector() override = default;

    /** @brief Returns the active `EditorUndoRedoManager` from `IdeamTasksPlugin`. */
    [[nodiscard]] godot::EditorUndoRedoManager* get_undo_redo() const override;

    /** @brief Returns `true` when `p_object` is a `TaskGraphResource`. */
    [[nodiscard]] bool _can_handle(godot::Object* p_object) const override;

    bool _parse_property(
            godot::Object* p_object,
            godot::Variant::Type p_type,
            const godot::String& p_name,
            godot::PropertyHint p_hint_type,
            const godot::String& p_hint_string,
            godot::BitField<godot::PropertyUsageFlags> p_usage_flags,
            bool p_wide) override;

    void _parse_begin(godot::Object* p_object) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
