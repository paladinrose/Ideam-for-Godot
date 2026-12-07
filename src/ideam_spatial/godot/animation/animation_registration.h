#pragma once

/**
 * @file animation_registration.h
 * @brief ClassDB and task-domain registration entry points for `IdeamAnimation` in `ideam_spatial`.
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

void register_animation_types(godot::ModuleInitializationLevel p_level);
void unregister_animation_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
