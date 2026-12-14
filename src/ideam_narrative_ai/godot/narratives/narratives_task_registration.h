#pragma once

/**
 * @file narratives_task_registration.h
 * @brief ADR 0003 task domain registration entry points for `IdeamNarratives`.
 */

namespace ideam::godot_ext {

/** @brief Registers all 16 `IdeamNarratives` DOD task logics with `IdeamTaskRegistry`. */
void register_narratives_task_domain();

/** @brief Unregisters `IdeamNarratives` factories from `IdeamTaskRegistry`. */
void unregister_narratives_task_domain();

} // namespace ideam::godot_ext
