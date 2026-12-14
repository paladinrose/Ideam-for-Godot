#pragma once

/**
 * @file minds_registration.h
 * @brief ClassDB, IdeamTaskRegistry, ToolRegistry, and EditorPlugin registration for `IdeamMinds`.
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers `IdeamMinds` runtime classes, task domain, `ToolRegistry` query service, and editor plugin.
 */
void register_minds_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters `ToolRegistry` hooks, `IdeamMinds` task domain, and editor plugin.
 */
void unregister_minds_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
