#pragma once

/**
 * @file ecology_registration.h
 * @brief Modular ClassDB and task domain registration hooks for `IdeamEcology` (`ideam_worldgen`).
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/** @brief Registers `IdeamEcology` Godot classes and task domain factories for `p_level`. */
void register_ecology_types(godot::ModuleInitializationLevel p_level);

/** @brief Unregisters `IdeamEcology` task domain factories for `p_level`. */
void unregister_ecology_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
