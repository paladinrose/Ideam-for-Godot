#pragma once

/**
 * @file primitives_task_registration.h
 * @brief Registers the core `"Primitives"` DOD task domain pack on `IdeamTaskRegistry`.
 */

namespace ideam::godot_ext {

/** @brief Registers the 5 Tier 0 primitive task logics onto `IdeamTaskRegistry`. */
void register_primitives_task_domain();

/** @brief Placeholder teardown hook (registry cleared centrally during `tasks` teardown). */
void unregister_primitives_task_domain();

} // namespace ideam::godot_ext
