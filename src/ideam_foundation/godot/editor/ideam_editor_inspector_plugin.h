#pragma once

/**
 * @file ideam_editor_inspector_plugin.h
 * @brief Base `EditorInspectorPlugin` injecting a shared `IdeamUndoRedo` stack into inspected objects.
 *
 * Bridges inspector property edits with 3D gizmos and `ToolContext` undo/redo stacks so
 * multi-surface editing actions share a unified history.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); all calls must run on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/tools/tool_context.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_inspector_plugin.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace ideam::godot_ext {

/**
 * @brief Base inspector plugin providing shared `ToolContext` and `IdeamUndoRedo` injection.
 */
class IDEAM_FOUNDATION_API IdeamEditorInspectorPlugin : public godot::EditorInspectorPlugin {
    GDCLASS(IdeamEditorInspectorPlugin, godot::EditorInspectorPlugin)

private:
    godot::Ref<ToolContext> tool_context_;
    godot::EditorUndoRedoManager *editor_undo_redo_ = nullptr;

protected:
    static void _bind_methods();

public:
    IdeamEditorInspectorPlugin() = default;
    ~IdeamEditorInspectorPlugin() override = default;

    /**
     * @brief Assigns the shared `ToolContext` supplying `IdeamUndoRedo` and theme state.
     * @param p_context Session `ToolContext` instance.
     */
    void set_tool_context(const godot::Ref<ToolContext> &p_context);

    /** @brief Returns the bound `ToolContext`, or null if unset. */
    [[nodiscard]] godot::Ref<ToolContext> get_tool_context() const { return tool_context_; }

    /**
     * @brief Assigns a non-owning `EditorUndoRedoManager` fallback used when `ToolContext` lacks one.
     * @param p_manager Editor undo/redo manager pointer (non-owning; may be `nullptr`).
     */
    void set_editor_undo_redo(godot::EditorUndoRedoManager *p_manager);

    /**
     * @brief Returns the active `EditorUndoRedoManager` fallback (subclasses may override).
     * @return Non-owning `EditorUndoRedoManager *`, or `nullptr` if unassigned.
     */
    [[nodiscard]] virtual godot::EditorUndoRedoManager *get_undo_redo() const { return editor_undo_redo_; }

    /**
     * @brief Resolves the shared `IdeamUndoRedo` instance from `tool_context_` when bound,
     *        or allocates a wrapper backed by `get_undo_redo()`.
     * @return Valid `Ref<IdeamUndoRedo>` connected to the editor undo/redo manager when available.
     */
    [[nodiscard]] godot::Ref<IdeamUndoRedo> resolve_shared_undo_redo() const;

    /** @brief Returns `false` by default; subclasses override to opt into supported objects. */
    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;

    /**
     * @brief Injects `resolve_shared_undo_redo()` into inspected objects exposing `set_undo_redo`
     *        or an `undo_redo` property.
     * @param p_object Inspected Godot object.
     */
    void _parse_begin(godot::Object *p_object) override;

    /** @brief Default no-op property hook returning `false` so subclasses override selectively. */
    bool _parse_property(
            godot::Object *p_object,
            godot::Variant::Type p_type,
            const godot::String &p_name,
            godot::PropertyHint p_hint_type,
            const godot::String &p_hint_string,
            godot::BitField<godot::PropertyUsageFlags> p_usage_flags,
            bool p_wide) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
