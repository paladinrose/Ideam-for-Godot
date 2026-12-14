#pragma once

/**
 * @file linguistics_task_registration.h
 * @brief ADR 0003 task domain registration entry points for `IdeamLinguistics`.
 */

namespace ideam::godot_ext {

/** @brief Registers all 7 `IdeamLinguistics` DOD task logics with `IdeamTaskRegistry`. */
void register_linguistics_task_domain();

/** @brief Unregisters `IdeamLinguistics` factories from `IdeamTaskRegistry`. */
void unregister_linguistics_task_domain();

} // namespace ideam::godot_ext
