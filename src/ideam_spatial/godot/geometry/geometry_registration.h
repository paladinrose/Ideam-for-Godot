#pragma once

/**
 * @file geometry_registration.h
 * @brief Modular ClassDB and task-domain registration hooks for `ideam_spatial/godot/geometry/`.
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_geometry_types(godot::ModuleInitializationLevel p_level);
void unregister_geometry_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
