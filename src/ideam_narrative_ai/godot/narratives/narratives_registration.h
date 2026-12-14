#pragma once

/**
 * @file narratives_registration.h
 * @brief ClassDB, `IdeamTaskRegistry`, and `EditorPlugin` registration for `IdeamNarratives`.
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers `IdeamNarratives` runtime classes, task domain, and editor plugins.
 */
void register_narratives_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters `IdeamNarratives` task domain and editor plugins.
 */
void unregister_narratives_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
