#pragma once

/**
 * @file design_undo_helper.h
 * @brief Shared cycle-free `IdeamUndoRedo` resolver for `IdeamDesign` runtime and editor code.
 */

#include "godot/geometry/geometry_resource.h"
#include "godot/tools/tool_registry.h"
#include "godot/utilities/ideam_undo_redo.h"

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif

namespace ideam::godot_ext::design::detail {

/**
 * @brief Returns `p_explicit` when valid, or instantiates a fresh `IdeamUndoRedo`
 *        wired to the active `EditorUndoRedoManager` published in `ToolRegistry`.
 */
[[nodiscard]] inline godot::Ref<IdeamUndoRedo> resolve_design_undo_redo(
    const godot::Ref<IdeamUndoRedo> &p_explicit = godot::Ref<IdeamUndoRedo>()
) {
    if (p_explicit.is_valid()) {
        return p_explicit;
    }
    godot::Ref<IdeamUndoRedo> ur;
    ur.instantiate();
#ifdef TOOLS_ENABLED
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
        if (auto *ed_ur = static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr)) {
            ur->set_editor_undo_redo(ed_ur);
        }
    }
#endif
    return ur;
}

} // namespace ideam::godot_ext::design::detail
