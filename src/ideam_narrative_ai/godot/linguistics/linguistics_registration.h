#pragma once

/**
 * @file linguistics_registration.h
 * @brief ClassDB, IdeamTaskRegistry, ToolRegistry, and EditorPlugin registration for `IdeamLinguistics`.
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers `IdeamLinguistics` runtime classes, task domain, `ToolRegistry` hooks, and editor plugins.
 */
void register_linguistics_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters `ToolRegistry` hooks, `IdeamLinguistics` task domain, and editor plugins.
 */
void unregister_linguistics_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
