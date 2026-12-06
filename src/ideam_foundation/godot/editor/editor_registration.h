#pragma once

/**
 * @file editor_registration.h
 * @brief Modular ClassDB registration hooks for `ideam_foundation/godot/editor/`.
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers editor-only plugin base classes (`IdeamEditorPlugin`, `IdeamEditorInspectorPlugin`)
 *        at `MODULE_INITIALIZATION_LEVEL_EDITOR` when `TOOLS_ENABLED`.
 */
void register_editor_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters editor domain state during module shutdown.
 */
void unregister_editor_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
