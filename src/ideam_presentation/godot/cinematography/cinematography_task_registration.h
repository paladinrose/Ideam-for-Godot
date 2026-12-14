#pragma once

/**
 * @file cinematography_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamCinematography` (`ideam_presentation`).
 *
 * Registers the `"IdeamCinematography"` `TaskDomainPack` (`2` Query, `2` Transform, `1` Metadata = `5`
 * DOD frustum culling, directional/collinear alignment, shadow transform batching, camera rig
 * priority blending, and depth-band partitioning tasks) with `IdeamTaskRegistry` at scene init.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *CINEMATOGRAPHY_TASK_DOMAIN_NAME   = "IdeamCinematography";
inline constexpr const char *CINEMATOGRAPHY_TASK_MANIFEST_PATH = "res://addons/ideam_presentation/resources/cinematography_task_manifest.tres";
inline constexpr int CINEMATOGRAPHY_TASK_MANIFEST_VERSION      = 1;

enum class CinematographyTransformLogicId : uint32_t {
    SHADOW_TRANSFORM_BATCH = 0,
    CAMERA_RIG_BLEND       = 1,
    COUNT                  = 2
};

enum class CinematographyQueryLogicId : uint32_t {
    FRUSTUM_QUERY     = 0,
    DIRECTIONAL_QUERY = 1,
    COUNT             = 2
};

enum class CinematographyMetadataLogicId : uint32_t {
    CAMERA_DEPTH_BAND_PARTITION = 0,
    COUNT                       = 1
};

void register_cinematography_task_domain();
void unregister_cinematography_task_domain();

} // namespace ideam::godot_ext
