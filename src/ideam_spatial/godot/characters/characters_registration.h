#pragma once

/**
 * @file characters_registration.h
 * @brief ClassDB registration entrypoints for IdeamCharacters classes, presets, and DOD task domain in `ideam_spatial`.
 */

#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/**
 * @brief Registers all C4.2 IdeamCharacters runtime resources, nodes, gizmos, DOD hosts, UI panels, presets, and task domains.
 */
void register_characters_types(godot::ModuleInitializationLevel p_level);

/**
 * @brief Unregisters IdeamCharacters task domains and metamorphic presets on module shutdown.
 */
void unregister_characters_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
