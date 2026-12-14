#pragma once

/**
 * @file communications_task_registration.h
 * @brief ADR 0003 domain pack registration for `IdeamCommunications` (`COM1`–`COM4`).
 */

namespace ideam::godot_ext {

/** @brief Registers the `"IdeamCommunications"` task domain pack in `IdeamTaskRegistry`. */
void register_communications_task_domain();

/** @brief Unregisters and deactivates the `"IdeamCommunications"` task domain pack. */
void unregister_communications_task_domain();

} // namespace ideam::godot_ext
