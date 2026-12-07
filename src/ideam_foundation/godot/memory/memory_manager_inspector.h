#pragma once

/**
 * @file memory_manager_inspector.h
 * @brief EditorInspectorPlugin injecting a "Profile Memory" launch button for `MemoryManagerResource`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace ideam::godot_ext {

/**
 * @brief Inspector plugin adding shared UndoRedo injection and a `MemoryProfiler` trigger to `MemoryManagerResource`.
 */
class IDEAM_FOUNDATION_API MemoryManagerInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(MemoryManagerInspector, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods();
    void _on_open_profiler_pressed(godot::Object* p_object);

public:
    MemoryManagerInspector() = default;
    ~MemoryManagerInspector() override = default;

    /** @brief Resolves the active `EditorUndoRedoManager` from `IdeamMemoryPlugin` when available. */
    [[nodiscard]] godot::EditorUndoRedoManager* get_undo_redo() const override;

    /** @brief Returns `true` when `p_object` is a `MemoryManagerResource`. */
    [[nodiscard]] bool _can_handle(godot::Object* p_object) const override;

    /** @brief Injects shared UndoRedo state and adds a "Profile Memory" button at the top of the inspector. */
    void _parse_begin(godot::Object* p_object) override;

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
