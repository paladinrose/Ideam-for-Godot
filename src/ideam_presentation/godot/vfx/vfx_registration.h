#pragma once

/**
 * @file vfx_registration.h
 * @brief Modular Godot class, task-domain, and D1.5a2 streaming registration for
 *        `IdeamVFX` (`ideam_presentation`).
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_vfx_types(godot::ModuleInitializationLevel p_level);
void unregister_vfx_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
