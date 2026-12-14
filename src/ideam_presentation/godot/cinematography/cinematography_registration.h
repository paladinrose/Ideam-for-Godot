#pragma once

/**
 * @file cinematography_registration.h
 * @brief Modular Godot class & task-domain registration for `IdeamCinematography` (`ideam_presentation`).
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_cinematography_types(godot::ModuleInitializationLevel p_level);
void unregister_cinematography_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
