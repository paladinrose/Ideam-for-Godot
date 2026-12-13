#pragma once

/**
 * @file wfc_registration.h
 * @brief ClassDB registration entrypoints for `IdeamWaveFunctionCollapse` in `ideam_worldgen`.
 */

#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/** @brief Registers runtime and editor `IdeamWaveFunctionCollapse` classes and task domain factories. */
void register_wfc_types(godot::ModuleInitializationLevel p_level);

/** @brief Unregisters `IdeamWaveFunctionCollapse` task domain callbacks on module shutdown. */
void unregister_wfc_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
