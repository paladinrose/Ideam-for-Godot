#pragma once

/**
 * @file games_registration.h
 * @brief ClassDB, DOD task domain, VR locomotion provider, and agent streaming handler registration
 *        for `IdeamGames` (`ideam_runtime_sim`).
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers `IdeamGames` classes and services for the given `ModuleInitializationLevel`.
 */
void register_games_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters `IdeamGames` services and task domain hooks for the given `ModuleInitializationLevel`.
 */
void unregister_games_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
