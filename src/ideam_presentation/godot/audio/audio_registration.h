#pragma once

/**
 * @file audio_registration.h
 * @brief Modular ClassDB, task-domain, `ToolRegistry` service hook, and editor plugin registration for `IdeamAudio`.
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

void register_audio_types(godot::ModuleInitializationLevel p_level);
void unregister_audio_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
