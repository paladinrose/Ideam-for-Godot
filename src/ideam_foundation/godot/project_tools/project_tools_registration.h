#pragma once

/**
 * @file project_tools_registration.h
 * @brief Modular ClassDB registration hooks for `ideam_foundation/godot/project_tools/`.
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers Project Tools blueprint schemas, dependency manifest, scaffold engine,
 *        and editor-only (`TOOLS_ENABLED`) workspace/plugin classes.
 */
void register_project_tools_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Tears down `IdeamProjectContributionRegistry` during `MODULE_INITIALIZATION_LEVEL_SCENE` exit.
 */
void unregister_project_tools_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
