#pragma once

/**
 * @file communications_registration.h
 * @brief ClassDB, `IdeamTaskRegistry`, `ToolRegistry`, and `EditorPlugin` registration for `IdeamCommunications`.
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers `IdeamCommunications` runtime classes, task domain, `ToolRegistry` service, and editor plugin.
 */
void register_communications_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters `ToolRegistry` hooks, `IdeamCommunications` task domain, and editor plugin.
 */
void unregister_communications_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
