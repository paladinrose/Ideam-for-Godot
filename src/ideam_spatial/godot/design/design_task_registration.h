#pragma once

/**
 * @file design_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamDesign` (`ideam_spatial`).
 *
 * Registers the `"IdeamDesign"` `TaskDomainPack` (3 Transform, 1 Metadata, 0 Query = 4 DOD
 * design layout/cascade/aperture/morph tasks) with `IdeamTaskRegistry` at scene init and
 * cleanly detaches factories prior to module unload.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *DESIGN_TASK_DOMAIN_NAME   = "IdeamDesign";
inline constexpr const char *DESIGN_TASK_MANIFEST_PATH = "res://addons/ideam_spatial/resources/design_task_manifest.tres";
inline constexpr int DESIGN_TASK_MANIFEST_VERSION      = 1;

/**
 * @brief Stable logic IDs for `IdeamDesign` Transform tasks.
 */
enum class DesignTransformLogicId : uint32_t {
    APERTURE_HOST_CUTOUT_BRIDGE     = 0,
    STRUCTURE_SOCKET_CONSTRAINT_SOLVE = 1,
    STYLE_3D_THEME_RESKIN           = 2,
    COUNT                           = 3
};

/**
 * @brief Stable logic IDs for `IdeamDesign` Metadata tasks.
 */
enum class DesignMetadataLogicId : uint32_t {
    PARAMETRIC_ASSEMBLY_MORPH = 0,
    COUNT                     = 1
};

/**
 * @brief Registers the `"IdeamDesign"` domain pack, UI generators, and runtime task factories.
 */
void register_design_task_domain();

/**
 * @brief Unregisters `"IdeamDesign"` callbacks from `ideam::core::IdeamTaskRegistry`.
 */
void unregister_design_task_domain();

} // namespace ideam::godot_ext
