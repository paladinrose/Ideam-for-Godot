#pragma once

/**
 * @file quantum_darwinism_registration.h
 * @brief Modular ClassDB & task-domain registration for `IdeamQuantumDarwinism` (`ideam_worldgen`).
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/** @brief Registers `IdeamQuantumDarwinism` runtime and editor classes for `p_level`. */
void register_quantum_darwinism_types(godot::ModuleInitializationLevel p_level);

/** @brief Unregisters `IdeamQuantumDarwinism` task domain for `p_level`. */
void unregister_quantum_darwinism_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
