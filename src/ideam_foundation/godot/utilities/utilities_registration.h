#pragma once

/**
 * @file utilities_registration.h
 * @brief Modular ClassDB registration hooks for `ideam_foundation` utilities.
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_utilities_types(godot::ModuleInitializationLevel p_level);
void unregister_utilities_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
