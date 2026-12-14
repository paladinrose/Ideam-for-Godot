#pragma once

/**
 * @file minds_task_registration.h
 * @brief ADR 0003 task domain registration entry points for `IdeamMinds`.
 */

namespace ideam::godot_ext {

/** @brief Registers all 12 `IdeamMinds` DOD task logics with `IdeamTaskRegistry`. */
void register_minds_task_domain();

/** @brief Unregisters `IdeamMinds` factories from `IdeamTaskRegistry`. */
void unregister_minds_task_domain();

} // namespace ideam::godot_ext
