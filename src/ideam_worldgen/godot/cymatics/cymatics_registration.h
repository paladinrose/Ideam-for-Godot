#pragma once

/**
 * @file cymatics_registration.h
 * @brief Modular ClassDB & task-domain registration for `IdeamCymatics` (`ideam_worldgen`).
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/** @brief Registers `IdeamCymatics` runtime and editor classes for `p_level`. */
void register_cymatics_types(godot::ModuleInitializationLevel p_level);

/** @brief Unregisters `IdeamCymatics` task domain and static state for `p_level`. */
void unregister_cymatics_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
