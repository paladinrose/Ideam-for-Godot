#pragma once

/**
 * @file geomorphology_registration.h
 * @brief Modular ClassDB and task domain registration hooks for `IdeamGeomorphology` (`ideam_worldgen`).
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/** @brief Registers `IdeamGeomorphology` Godot classes and task domain factories for `p_level`. */
void register_geomorphology_types(godot::ModuleInitializationLevel p_level);

/** @brief Unregisters `IdeamGeomorphology` task domain factories for `p_level`. */
void unregister_geomorphology_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
