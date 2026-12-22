#pragma once

/**
 * @file primitives_registration.h
 * @brief Class registration hooks for Tier 0 foundational workflow/constraint primitives.
 */

#include <godot_cpp/godot.hpp>

namespace ideam::godot_ext {

/** @brief Registers Tier 0 primitive resources (`BudgetDistributionResource`, etc.) with Godot ClassDB. */
void register_primitives_types(godot::ModuleInitializationLevel p_level);

/** @brief Unregisters or tears down Tier 0 primitive state. */
void unregister_primitives_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext
