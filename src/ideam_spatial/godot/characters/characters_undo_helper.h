#pragma once

/**
 * @file characters_undo_helper.h
 * @brief Shared cycle-free `IdeamUndoRedo` resolver for `IdeamCharacters` runtime and gizmo code.
 */

#include "godot/geometry/geometry_resource.h"
#include "godot/tools/tool_registry.h"
#include "godot/utilities/ideam_undo_redo.h"

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif

namespace ideam::godot_ext::characters::detail {

/**
 * @brief Returns `p_explicit` when valid, or instantiates a fresh `IdeamUndoRedo`
 *        wired to the active `EditorUndoRedoManager` published in `ToolRegistry`.
 */
[[nodiscard]] inline godot::Ref<IdeamUndoRedo> resolve_characters_undo_redo(
    const godot::Ref<IdeamUndoRedo> &p_explicit = godot::Ref<IdeamUndoRedo>()
) {
    godot::Ref<IdeamUndoRedo> ur = p_explicit;
    if (ur.is_null()) {
        ur.instantiate();
    }
#ifdef TOOLS_ENABLED
    if (ur->get_editor_undo_redo() == nullptr) {
        if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
                godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
            if (auto *ed_ur = static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr)) {
                ur->set_editor_undo_redo(ed_ur);
            }
        }
    }
#endif
    return ur;
}

} // namespace ideam::godot_ext::characters::detail
