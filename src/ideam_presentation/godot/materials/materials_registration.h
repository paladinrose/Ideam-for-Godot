#pragma once

/**
 * @file materials_registration.h
 * @brief Modular Godot class & task-domain registration for `IdeamMaterials` (`ideam_presentation`).
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_materials_types(godot::ModuleInitializationLevel p_level);
void unregister_materials_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
