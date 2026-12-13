#pragma once

/**
 * @file worldgen_undo_helper.h
 * @brief Shared cycle-free `IdeamUndoRedo` and `EditorUndoRedoManager` resolver for `ideam_worldgen`.
 */

#include "godot/tools/tool_registry.h"
#include "godot/utilities/ideam_undo_redo.h"

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif

namespace ideam::godot_ext::worldgen::detail {

/// Neutral `ToolRegistry` service ID published by Ideam editor plugins for Undo/Redo dispatch.
inline constexpr const char *WORLDGEN_EDITOR_UNDO_REDO_SERVICE_ID = "ideam.editor_undo_redo";

#ifdef TOOLS_ENABLED
/**
 * @brief Looks up the active `EditorUndoRedoManager` registered in `ToolRegistry`, or `nullptr`.
 */
[[nodiscard]] inline godot::EditorUndoRedoManager *find_worldgen_editor_undo_redo() {
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(WORLDGEN_EDITOR_UNDO_REDO_SERVICE_ID))) {
        return static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr);
    }
    return nullptr;
}
#endif

/**
 * @brief Returns `p_explicit` when valid, or instantiates a fresh `IdeamUndoRedo`
 *        wired to the active `EditorUndoRedoManager` published in `ToolRegistry`.
 */
[[nodiscard]] inline godot::Ref<IdeamUndoRedo> resolve_worldgen_undo_redo(
    const godot::Ref<IdeamUndoRedo> &p_explicit = godot::Ref<IdeamUndoRedo>()
) {
    godot::Ref<IdeamUndoRedo> ur = p_explicit;
    if (ur.is_null()) {
        ur.instantiate();
    }
#ifdef TOOLS_ENABLED
    if (ur->get_editor_undo_redo() == nullptr) {
        if (godot::EditorUndoRedoManager *ed_ur = find_worldgen_editor_undo_redo()) {
            ur->set_editor_undo_redo(ed_ur);
        }
    }
#endif
    return ur;
}

} // namespace ideam::godot_ext::worldgen::detail
