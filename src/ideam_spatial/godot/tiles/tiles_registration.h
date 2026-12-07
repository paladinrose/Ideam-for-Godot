#pragma once

/**
 * @file tiles_registration.h
 * @brief ClassDB and ADR 0003 task domain registration entry points for `IdeamTiles` (`ideam_spatial`).
 */

#include "export.h"

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers all `IdeamTiles` runtime resources, nodes, gizmo, UI controls,
 *        task domain pack (`MODULE_INITIALIZATION_LEVEL_SCENE`), and `#ifdef TOOLS_ENABLED`
 *        editor inspectors & plugin (`MODULE_INITIALIZATION_LEVEL_EDITOR`).
 */
IDEAM_SPATIAL_API void register_tiles_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters `IdeamTiles` task domain callbacks during library teardown.
 */
IDEAM_SPATIAL_API void unregister_tiles_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
