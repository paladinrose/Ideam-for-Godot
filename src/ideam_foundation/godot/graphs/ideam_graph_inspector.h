#pragma once

/**
 * @file ideam_graph_inspector.h
 * @brief Base EditorInspectorPlugin for `IdeamGraphResource` assets.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/classes/object.hpp>

namespace ideam::godot_ext {

/**
 * @brief Inspector plugin injecting undo/redo context into `IdeamGraphResource` assets.
 */
class IDEAM_FOUNDATION_API IdeamGraphInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(IdeamGraphInspector, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods();

public:
    IdeamGraphInspector() = default;
    ~IdeamGraphInspector() override = default;

    /** @brief Returns the active `EditorUndoRedoManager` bound to `IdeamGraphsPlugin`. */
    [[nodiscard]] godot::EditorUndoRedoManager* get_undo_redo() const override;

    /** @brief Returns `true` when `p_object` is an `IdeamGraphResource`. */
    [[nodiscard]] bool _can_handle(godot::Object* p_object) const override;

    bool _parse_property(
            godot::Object* p_object,
            godot::Variant::Type p_type,
            const godot::String& p_name,
            godot::PropertyHint p_hint_type,
            const godot::String& p_hint_string,
            godot::BitField<godot::PropertyUsageFlags> p_usage_flags,
            bool p_wide) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
