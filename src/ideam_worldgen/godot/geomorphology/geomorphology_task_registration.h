#pragma once

/**
 * @file geomorphology_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamGeomorphology` (`ideam_worldgen`).
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *GEOMORPHOLOGY_TASK_DOMAIN_NAME   = "IdeamGeomorphology";
inline constexpr const char *GEOMORPHOLOGY_TASK_MANIFEST_PATH = "res://addons/ideam_worldgen/resources/geomorphology_task_manifest.tres";
inline constexpr int GEOMORPHOLOGY_TASK_MANIFEST_VERSION      = 2;

/** @brief Stable logic IDs for `IdeamGeomorphology` Metadata tasks. */
enum class GeomorphologyMetadataLogicId : uint32_t {
    DRAINAGE_BASIN_AND_STRAHLER_PARTITION = 0,
    COUNT                                 = 1
};

/** @brief Stable logic IDs for `IdeamGeomorphology` Query tasks. */
enum class GeomorphologyQueryLogicId : uint32_t {
    GEOMORPHIC_HAZARD_AND_RESOURCE_VEIN = 0,
    COUNT                               = 1
};

/** @brief Stable logic IDs for `IdeamGeomorphology` Transform tasks. */
enum class GeomorphologyTransformLogicId : uint32_t {
    TECTONIC_UPLIFT_AND_OROGENY        = 0,
    SHALLOW_WATER_PIPE_HYDROLOGY       = 1,
    STREAM_POWER_AND_TALUS_EROSION     = 2,
    GROUNDWATER_KARST_AND_PEDOGENESIS  = 3,
    COUNT                              = 4
};

/** @brief Registers the `"IdeamGeomorphology"` domain pack, UI generators, and runtime task factories. */
void register_geomorphology_task_domain();

/** @brief Unregisters `"IdeamGeomorphology"` callbacks from `ideam::core::IdeamTaskRegistry`. */
void unregister_geomorphology_task_domain();

} // namespace ideam::godot_ext
