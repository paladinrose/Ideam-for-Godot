#pragma once

/**
 * @file gizmos_registration.h
 * @brief Modular ClassDB registration hooks for `ideam_foundation` trans-environment gizmos.
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers runtime gizmo classes at `MODULE_INITIALIZATION_LEVEL_SCENE` and editor-only
 *        `IdeamEditorGizmoAdapter` at `MODULE_INITIALIZATION_LEVEL_EDITOR` (`#ifdef TOOLS_ENABLED`).
 * @param p_level Active GDExtension initialization level.
 */
void register_gizmos_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters or releases gizmos module state at `p_level`.
 * @param p_level Active GDExtension termination level.
 */
void unregister_gizmos_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
