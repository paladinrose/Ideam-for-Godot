#pragma once

/**
 * @file cymatics_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamCymatics` (`ideam_worldgen`).
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *CYMATICS_TASK_DOMAIN_NAME   = "IdeamCymatics";
inline constexpr const char *CYMATICS_TASK_MANIFEST_PATH = "res://addons/ideam_worldgen/resources/cymatics_task_manifest.tres";
inline constexpr int CYMATICS_TASK_MANIFEST_VERSION      = 1;

/** @brief Stable logic IDs for `IdeamCymatics` Metadata tasks. */
enum class CymaticsMetadataLogicId : uint32_t {
    ACOUSTIC_SHADOW_ZONE = 0,
    COUNT                = 1
};

/** @brief Stable logic IDs for `IdeamCymatics` Transform tasks. */
enum class CymaticsTransformLogicId : uint32_t {
    ACOUSTIC_WAVE_PROPAGATION          = 0,
    CYMATIC_CHLADNI_MODAL_FIELD        = 1,
    CYMATIC_PARTICLE_NODAL_DRIFT       = 2,
    CYMATIC_MESH_RESONANCE             = 3,
    ACOUSTIC_DIRECTIONAL_SECTOR_REDUCE = 4,
    COUNT                              = 5
};

/** @brief Registers the `"IdeamCymatics"` domain pack, UI generators, and runtime task factories. */
void register_cymatics_task_domain();

/** @brief Unregisters `"IdeamCymatics"` callbacks from `ideam::core::IdeamTaskRegistry`. */
void unregister_cymatics_task_domain();

} // namespace ideam::godot_ext
