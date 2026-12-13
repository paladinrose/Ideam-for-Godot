#pragma once

/**
 * @file world_streaming_registration.h
 * @brief Modular Godot ClassDB & task domain registration entry points for `IdeamWorldStreaming` (`ideam_worldgen`).
 */

#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/** @brief Registers `IdeamWorldStreaming` classes and task domain for `p_level`. */
void register_world_streaming_types(godot::ModuleInitializationLevel p_level);

/** @brief Unregisters `IdeamWorldStreaming` task domain callbacks for `p_level`. */
void unregister_world_streaming_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
