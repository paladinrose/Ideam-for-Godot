#pragma once

/**
 * @file design_registration.h
 * @brief ClassDB registration entrypoints for IdeamDesign classes and DOD task domain in ideam_spatial.
 */

#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers all IdeamDesign runtime, UI, gizmo, task-domain, and editor classes.
 */
void register_design_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters IdeamDesign domain tasks on module shutdown.
 */
void unregister_design_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
