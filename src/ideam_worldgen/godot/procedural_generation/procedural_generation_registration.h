#pragma once

/**
 * @file procedural_generation_registration.h
 * @brief ClassDB registration entrypoints for `IdeamProceduralGeneration` in `ideam_worldgen`.
 */

#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/** @brief Registers runtime and editor `IdeamProceduralGeneration` classes and task domain factories. */
void register_procedural_generation_types(godot::ModuleInitializationLevel p_level);

/** @brief Unregisters `IdeamProceduralGeneration` task domain callbacks on module shutdown. */
void unregister_procedural_generation_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
