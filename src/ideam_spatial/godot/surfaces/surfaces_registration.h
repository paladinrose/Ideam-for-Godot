#pragma once

/**
 * @file surfaces_registration.h
 * @brief ClassDB registration entry points for `IdeamSurfaces` runtime and editor types.
 */

#include "export.h"

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers all `IdeamSurfaces` resources, nodes, gizmos, runtime UI, and editor tools.
 */
IDEAM_SPATIAL_API void register_surfaces_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters or cleans up `IdeamSurfaces` domain hooks during library teardown.
 */
IDEAM_SPATIAL_API void unregister_surfaces_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
