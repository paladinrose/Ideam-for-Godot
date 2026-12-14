#pragma once

/**
 * @file navigation_registration.h
 * @brief Modular Godot class & task-domain registration for `IdeamNavigation` (`ideam_runtime_sim`).
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers `IdeamNavigation` Godot classes and `"IdeamNavigation"` task domain.
 */
void register_navigation_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters `IdeamNavigation` task domain callbacks prior to shutdown.
 */
void unregister_navigation_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
