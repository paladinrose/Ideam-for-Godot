#pragma once

/**
 * @file mesh_registration.h
 * @brief Modular ClassDB registration hooks for `ideam_spatial/godot/mesh/`.
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_mesh_types(godot::ModuleInitializationLevel p_level);
void unregister_mesh_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
