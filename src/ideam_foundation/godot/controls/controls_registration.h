#pragma once

/**
 * @file controls_registration.h
 * @brief Modular ClassDB registration hooks for `ideam_foundation` controls.
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers `ideam_foundation` 2D/3D/runtime control and styling classes at `MODULE_INITIALIZATION_LEVEL_SCENE`.
 * @param p_level Active GDExtension initialization level.
 */
void register_controls_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters or cleans up `ideam_foundation` control resources during teardown.
 * @param p_level Active GDExtension termination level.
 */
void unregister_controls_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
