#pragma once

/**
 * @file climatology_registration.h
 * @brief Modular ClassDB and task domain registration hooks for `IdeamClimatology` (`ideam_worldgen`).
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/** @brief Registers `IdeamClimatology` Godot classes and task domain factories for `p_level`. */
void register_climatology_types(godot::ModuleInitializationLevel p_level);

/** @brief Unregisters `IdeamClimatology` task domain factories for `p_level`. */
void unregister_climatology_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
