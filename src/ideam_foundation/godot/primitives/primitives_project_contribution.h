#pragma once

/**
 * @file primitives_project_contribution.h
 * @brief Fluid Tier 2 `ProjectTools` manifest & script template contribution for Tier 0 primitives.
 *
 * Scaffolds starter folders, `@ref:`-wired constraint resources, and an `ElasticCycleResource`
 * script skeleton only—never finished content—so it stays flexible during dogfooding.
 */

namespace ideam::godot_ext {

/** @brief Registers the `"IdeamPrimitives"` `ProjectModuleManifest` and `ElasticCycleResource` script template. */
void register_primitives_project_contribution();

/** @brief Unregisters `"IdeamPrimitives"` from `IdeamProjectContributionRegistry`. */
void unregister_primitives_project_contribution();

} // namespace ideam::godot_ext
