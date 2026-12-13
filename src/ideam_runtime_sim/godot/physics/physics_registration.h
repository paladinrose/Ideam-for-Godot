#pragma once

/**
 * @file physics_registration.h
 * @brief Modular Godot ClassDB & task-domain registration entry points for `IdeamPhysics` (`ideam_runtime_sim`).
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_physics_types(godot::ModuleInitializationLevel p_level);
void unregister_physics_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
