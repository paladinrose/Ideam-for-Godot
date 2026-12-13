#pragma once

/**
 * @file climatology_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamClimatology` (`ideam_worldgen`).
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *CLIMATOLOGY_TASK_DOMAIN_NAME   = "IdeamClimatology";
inline constexpr const char *CLIMATOLOGY_TASK_MANIFEST_PATH = "res://addons/ideam_worldgen/resources/climatology_task_manifest.tres";
inline constexpr int CLIMATOLOGY_TASK_MANIFEST_VERSION      = 2;

/** @brief Stable logic IDs for `IdeamClimatology` Metadata tasks. */
enum class ClimatologyMetadataLogicId : uint32_t {
    KOPPEN_AND_AIR_MASS_FRONT_PARTITION = 0,
    COUNT                               = 1
};

/** @brief Stable logic IDs for `IdeamClimatology` Query tasks. */
enum class ClimatologyQueryLogicId : uint32_t {
    SEVERE_WEATHER_AND_VORTEX_HAZARD = 0,
    COUNT                            = 1
};

/** @brief Stable logic IDs for `IdeamClimatology` Transform tasks. */
enum class ClimatologyTransformLogicId : uint32_t {
    SOLAR_RADIATIVE_AND_SYNOPTIC_PRESSURE     = 0,
    GEOSTROPHIC_AND_OROGRAPHIC_WIND           = 1,
    CLAUSIUS_CLAPEYRON_AND_FOEHN_MICROPHYSICS = 2,
    SUPERCELL_MESOCYCLONE_AND_TORNADO_VORTEX  = 3,
    COUNT                                     = 4
};

/** @brief Registers the `"IdeamClimatology"` domain pack, UI generators, and runtime task factories. */
void register_climatology_task_domain();

/** @brief Unregisters `"IdeamClimatology"` callbacks from `ideam::core::IdeamTaskRegistry`. */
void unregister_climatology_task_domain();

} // namespace ideam::godot_ext
