#pragma once

/**
 * @file procedural_generation_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamProceduralGeneration` (`ideam_worldgen`).
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *PROCGEN_TASK_DOMAIN_NAME   = "IdeamProceduralGeneration";
inline constexpr const char *PROCGEN_TASK_MANIFEST_PATH = "res://addons/ideam_worldgen/resources/procedural_generation_task_manifest.tres";
inline constexpr int PROCGEN_TASK_MANIFEST_VERSION      = 3;

/** @brief Stable logic IDs for `IdeamProceduralGeneration` Metadata tasks. */
enum class ProcGenMetadataLogicId : uint32_t {
    CASCADE_RULE_COMPILE = 0,
    COUNT                = 1
};

/** @brief Stable logic IDs for `IdeamProceduralGeneration` Query tasks. */
enum class ProcGenQueryLogicId : uint32_t {
    REFLECTION_SELECTOR_MATCH = 0,
    COUNT                     = 1
};

/** @brief Stable logic IDs for `IdeamProceduralGeneration` Transform tasks. */
enum class ProcGenTransformLogicId : uint32_t {
    PATTERN_DOMAIN_INITIALIZE       = 0,
    HIERARCHY_CARDINALITY_PROPAGATE = 1,
    COUNT                           = 2
};

/** @brief Registers the `"IdeamProceduralGeneration"` domain pack, UI generators, and runtime task factories. */
void register_procedural_generation_task_domain();

/** @brief Unregisters `"IdeamProceduralGeneration"` callbacks from `ideam::core::IdeamTaskRegistry`. */
void unregister_procedural_generation_task_domain();

} // namespace ideam::godot_ext
