#pragma once

/**
 * @file navigation_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamNavigation` (`ideam_runtime_sim`).
 *
 * Registers the `"IdeamNavigation"` `TaskDomainPack` (5 Transform, 2 Query, 1 Metadata = 8 DOD
 * NavigationServer, flow-field, crowd steering, and influence-map tasks) with `IdeamTaskRegistry`
 * at scene init and cleanly detaches factories prior to module unload.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *NAVIGATION_TASK_DOMAIN_NAME   = "IdeamNavigation";
inline constexpr const char *NAVIGATION_TASK_MANIFEST_PATH = "res://addons/ideam_runtime_sim/resources/navigation_task_manifest.tres";
inline constexpr int NAVIGATION_TASK_MANIFEST_VERSION      = 1;

/**
 * @brief Stable logic IDs for `IdeamNavigation` Transform tasks.
 */
enum class NavigationTransformLogicId : uint32_t {
    NAV_SERVER_PATH_BATCH        = 0,
    FLOW_FIELD_SOLVE             = 1,
    FLOW_FIELD_SAMPLE            = 2,
    CROWD_STEERING               = 3,
    INFLUENCE_MAP_DIFFUSE_DECAY  = 4,
    COUNT                        = 5
};

/**
 * @brief Stable logic IDs for `IdeamNavigation` Query tasks.
 */
enum class NavigationQueryLogicId : uint32_t {
    NAV_ARRIVAL_AND_PROXIMITY = 0,
    INFLUENCE_THRESHOLD       = 1,
    COUNT                     = 2
};

/**
 * @brief Stable logic IDs for `IdeamNavigation` Metadata tasks.
 */
enum class NavigationMetadataLogicId : uint32_t {
    NAV_SPATIAL_CELL_AND_LAYER = 0,
    COUNT                      = 1
};

/**
 * @brief Registers the `"IdeamNavigation"` domain pack, UI generators, and runtime task factories.
 */
void register_navigation_task_domain();

/**
 * @brief Unregisters `"IdeamNavigation"` callbacks from `ideam::core::IdeamTaskRegistry`.
 */
void unregister_navigation_task_domain();

} // namespace ideam::godot_ext
