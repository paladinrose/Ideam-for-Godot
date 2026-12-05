#pragma once

/**
 * @file tools_registration.h
 * @brief Modular ClassDB registration and singleton teardown hooks for `ideam_foundation` 5-tier tools.
 */

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers `ideam_foundation` 5-tier tool contract, workspace, and bridge classes at `MODULE_INITIALIZATION_LEVEL_SCENE`.
 * @param p_level Active GDExtension initialization level.
 */
void register_tools_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Clears `ToolRegistry` and `BridgeContractRegistry` singletons during teardown.
 * @param p_level Active GDExtension termination level.
 */
void unregister_tools_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
