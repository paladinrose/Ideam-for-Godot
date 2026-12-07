#pragma once

/**
 * @file splines_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamSplines` (`ideam_spatial`).
 *
 * Registers the `"IdeamSplines"` `TaskDomainPack` (10 Transform, 1 Query, 1 Metadata = 12 DOD spline tasks)
 * with `IdeamTaskRegistry` in `ideam_foundation` at `MODULE_INITIALIZATION_LEVEL_SCENE` and
 * cleanly detaches factories during module teardown.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *SPLINES_TASK_DOMAIN_NAME   = "IdeamSplines";
inline constexpr const char *SPLINES_TASK_MANIFEST_PATH = "res://addons/ideam_spatial/resources/splines_task_manifest.tres";
inline constexpr int SPLINES_TASK_MANIFEST_VERSION      = 1;

/**
 * @brief Stable logic IDs for `IdeamSplines` Metadata tasks.
 */
enum class SplinesMetadataLogicId : uint32_t {
    ARC_LENGTH_LUT = 0,
    COUNT          = 1
};

/**
 * @brief Stable logic IDs for `IdeamSplines` Query tasks.
 */
enum class SplinesQueryLogicId : uint32_t {
    THRESHOLD_AND_CORRIDOR = 0,
    COUNT                  = 1
};

/**
 * @brief Stable logic IDs for `IdeamSplines` Transform tasks.
 */
enum class SplinesTransformLogicId : uint32_t {
    INVERSE_ROOT_SOLVE_1D    = 0,
    COLOR_GRADIENT_MAP_4D    = 1,
    BATCH_EVALUATE           = 2,
    BISHOP_FRAME_SWEEP       = 3,
    CLOSEST_POINT_PROJECT    = 4,
    CURVILINEAR_CAGE_DEFORM  = 5,
    FLATTEN_TO_POLYLINE      = 6,
    MESH_EXTRUDE_AND_DEFORM  = 7,
    PHYSICS_ROPE_BRIDGE      = 8,
    VECTOR_FIELD_SWIRL       = 9,
    COUNT                    = 10
};

/**
 * @brief Registers the `"IdeamSplines"` domain pack, UI generators, and runtime task factories
 *        with `ideam::core::IdeamTaskRegistry`.
 */
void register_splines_task_domain();

/**
 * @brief Clears `"IdeamSplines"` domain callbacks from `ideam::core::IdeamTaskRegistry`
 *        prior to `ideam_spatial` DLL unload.
 */
void unregister_splines_task_domain();

} // namespace ideam::godot_ext
