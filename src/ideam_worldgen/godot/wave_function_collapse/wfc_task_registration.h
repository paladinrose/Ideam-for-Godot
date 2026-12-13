#pragma once

/**
 * @file wfc_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamWaveFunctionCollapse` (`ideam_worldgen`).
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *WFC_TASK_DOMAIN_NAME   = "IdeamWaveFunctionCollapse";
inline constexpr const char *WFC_TASK_MANIFEST_PATH = "res://addons/ideam_worldgen/resources/wfc_task_manifest.tres";
inline constexpr int WFC_TASK_MANIFEST_VERSION      = 2;

/** @brief Stable logic IDs for `IdeamWaveFunctionCollapse` Metadata tasks. */
enum class WFCMetadataLogicId : uint32_t {
    WFC_ENTROPY_PARTITION = 0,
    COUNT                 = 1
};

/** @brief Stable logic IDs for `IdeamWaveFunctionCollapse` Query tasks. */
enum class WFCQueryLogicId : uint32_t {
    WFC_CONTRADICTION_DETECT = 0,
    COUNT                    = 1
};

/** @brief Stable logic IDs for `IdeamWaveFunctionCollapse` Transform tasks. */
enum class WFCTransformLogicId : uint32_t {
    WFC_FORWARD_COLLAPSE_AND_PROPAGATE = 0,
    COUNT                              = 1
};

/** @brief Registers the `"IdeamWaveFunctionCollapse"` domain pack, UI generators, and runtime task factories. */
void register_wfc_task_domain();

/** @brief Unregisters `"IdeamWaveFunctionCollapse"` callbacks from `ideam::core::IdeamTaskRegistry`. */
void unregister_wfc_task_domain();

} // namespace ideam::godot_ext
