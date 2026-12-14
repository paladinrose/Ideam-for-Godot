#pragma once

/**
 * @file networking_registration.h
 * @brief Modular Godot class & task-domain registration for `IdeamNetworking` (`ideam_runtime_sim`).
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_networking_types(godot::ModuleInitializationLevel p_level);
void unregister_networking_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
