#pragma once

/**
 * @file tutorials_registration.h
 * @brief Modular ClassDB registration hooks for `ideam_foundation` Tutorials classes.
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers runtime Tutorials resources, UI, and co-pilot classes at
 *        `MODULE_INITIALIZATION_LEVEL_SCENE` and `IdeamTutorialsPlugin` at
 *        `MODULE_INITIALIZATION_LEVEL_EDITOR` (`#ifdef TOOLS_ENABLED`).
 * @param p_level Active GDExtension initialization level.
 */
void register_tutorials_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters or releases Tutorials module state at `p_level`.
 * @param p_level Active GDExtension termination level.
 */
void unregister_tutorials_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
