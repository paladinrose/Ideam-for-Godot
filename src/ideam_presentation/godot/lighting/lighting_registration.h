#pragma once

/**
 * @file lighting_registration.h
 * @brief Modular Godot class & task-domain registration for `IdeamLighting` (`ideam_presentation`).
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_lighting_types(godot::ModuleInitializationLevel p_level);
void unregister_lighting_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
