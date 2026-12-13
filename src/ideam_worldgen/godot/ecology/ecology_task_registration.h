#pragma once

/**
 * @file ecology_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamEcology` (`ideam_worldgen`).
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *ECOLOGY_TASK_DOMAIN_NAME   = "IdeamEcology";
inline constexpr const char *ECOLOGY_TASK_MANIFEST_PATH = "res://addons/ideam_worldgen/resources/ecology_task_manifest.tres";
inline constexpr int ECOLOGY_TASK_MANIFEST_VERSION      = 2;

/** @brief Stable logic IDs for `IdeamEcology` Metadata tasks. */
enum class EcologyMetadataLogicId : uint32_t {
    HOLDRIDGE_LIFE_ZONE_AND_SERAL_PARTITION = 0,
    COUNT                                   = 1
};

/** @brief Stable logic IDs for `IdeamEcology` Query tasks. */
enum class EcologyQueryLogicId : uint32_t {
    ECOLOGICAL_HARVEST_AND_WILDFIRE_HAZARD = 0,
    COUNT                                  = 1
};

/** @brief Stable logic IDs for `IdeamEcology` Transform tasks. */
enum class EcologyTransformLogicId : uint32_t {
    WHITTAKER_NICHE_AND_CANOPY_PRODUCTIVITY  = 0,
    BIOGEOCHEMICAL_NUTRIENT_AND_SUCCESSION   = 1,
    ROTHERMEL_WILDFIRE_AND_DISTURBANCE       = 2,
    LOTKA_VOLTERRA_TROPHIC_WEB               = 3,
    COUNT                                    = 4
};

/** @brief Registers the `"IdeamEcology"` domain pack, UI generators, and runtime task factories. */
void register_ecology_task_domain();

/** @brief Unregisters `"IdeamEcology"` callbacks from `ideam::core::IdeamTaskRegistry`. */
void unregister_ecology_task_domain();

} // namespace ideam::godot_ext
