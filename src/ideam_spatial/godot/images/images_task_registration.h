#pragma once

/**
 * @file images_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamImages` (`ideam_spatial`).
 *
 * Registers the `"IdeamImages"` `TaskDomainPack` (15 Transform, 1 Query, 0 Metadata = 16 DOD image tasks)
 * with `IdeamTaskRegistry` in `ideam_foundation` at `MODULE_INITIALIZATION_LEVEL_SCENE` and
 * cleanly detaches factories during module teardown.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *IMAGES_TASK_DOMAIN_NAME   = "IdeamImages";
inline constexpr const char *IMAGES_TASK_MANIFEST_PATH = "res://addons/ideam_spatial/resources/images_task_manifest.tres";
inline constexpr int IMAGES_TASK_MANIFEST_VERSION      = 1;

/**
 * @brief Stable logic IDs for `IdeamImages` Query tasks.
 */
enum class ImagesQueryLogicId : uint32_t {
    GRADIENT_MAGNITUDE = 0,
    COUNT              = 1
};

/**
 * @brief Stable logic IDs for `IdeamImages` Transform tasks.
 */
enum class ImagesTransformLogicId : uint32_t {
    BILATERAL_DENOISE        = 0,
    CHANNEL_EXTRACT          = 1,
    CHANNEL_PACK             = 2,
    HISTOGRAM_EQUALIZE       = 3,
    MIPMAP_DOWNSAMPLE        = 4,
    MORPHOLOGICAL_FILTER     = 5,
    NORMALIZE_SCALAR         = 6,
    NORMAL_FROM_HEIGHTMAP    = 7,
    PALETTE_LUT              = 8,
    RAW_EXPORT               = 9,
    RAW_IMPORT               = 10,
    SEAMLESS_TILE_BLEND      = 11,
    SPATIAL_2D_EXPORT        = 12,
    SPATIAL_2D_IMPORT        = 13,
    TEXTURE_2D_SERVER_UPDATE = 14,
    COUNT                    = 15
};

/**
 * @brief Registers the `"IdeamImages"` domain pack, UI generators, and runtime task factories
 *        with `ideam::core::IdeamTaskRegistry`.
 */
void register_images_task_domain();

/**
 * @brief Clears `"IdeamImages"` domain callbacks from `ideam::core::IdeamTaskRegistry`
 *        prior to `ideam_spatial` DLL unload.
 */
void unregister_images_task_domain();

} // namespace ideam::godot_ext
