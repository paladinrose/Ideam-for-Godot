#pragma once

/**
 * @file splines_registration.h
 * @brief Modular ClassDB registration hooks for `ideam_spatial/godot/splines/`.
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers all runtime `IdeamSplines` resources, SceneTree nodes, and UI/tweening classes.
 * @param p_level Active GDExtension module initialization level.
 */
void register_splines_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Performs teardown for `IdeamSplines` registrations at the corresponding level.
 * @param p_level Active GDExtension module initialization level.
 */
void unregister_splines_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
