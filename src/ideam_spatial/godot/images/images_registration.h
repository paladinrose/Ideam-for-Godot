#pragma once

/**
 * @file images_registration.h
 * @brief Modular ClassDB & task-domain registration for `ideam_spatial/godot/images/`.
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers `IdeamImages` runtime classes and the `"IdeamImages"` task domain.
 */
void register_images_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters `IdeamImages` task domain factories prior to `ideam_spatial` unload.
 */
void unregister_images_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
