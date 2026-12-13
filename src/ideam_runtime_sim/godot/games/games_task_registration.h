#pragma once

/**
 * @file games_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamGames` (`ideam_runtime_sim`).
 *
 * Registers the `"IdeamGames"` `TaskDomainPack` (13 Transform including `GaugeBatchTelemetry`,
 * 4 Query, 2 Metadata = 19 DOD gameplay tasks) with `IdeamTaskRegistry` at scene init and
 * cleanly detaches factories prior to module unload.
 */

namespace ideam::godot_ext {

/**
 * @brief Registers the `"IdeamGames"` domain pack, UI generators, and runtime task factories.
 */
void register_games_task_domain();

/**
 * @brief Unregisters `"IdeamGames"` callbacks from `ideam::core::IdeamTaskRegistry`.
 */
void unregister_games_task_domain();

} // namespace ideam::godot_ext
