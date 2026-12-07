#pragma once

/**
 * @file tiles_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamTiles` (`ideam_spatial`).
 *
 * Registers the `"IdeamTiles"` `TaskDomainPack` (6 Transform, 2 Query, 1 Metadata = 9 DOD tile tasks)
 * with `IdeamTaskRegistry` in `ideam_foundation` at `MODULE_INITIALIZATION_LEVEL_SCENE` and
 * cleanly detaches factories during module teardown.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *TILES_TASK_DOMAIN_NAME   = "IdeamTiles";
inline constexpr const char *TILES_TASK_MANIFEST_PATH = "res://addons/ideam_spatial/resources/tiles_task_manifest.tres";
inline constexpr int TILES_TASK_MANIFEST_VERSION      = 1;

/**
 * @brief Stable logic IDs for `IdeamTiles` Metadata tasks.
 */
enum class TilesMetadataLogicId : uint32_t {
    GENERATION_AND_HEX_PARTITION = 0,
    COUNT                        = 1
};

/**
 * @brief Stable logic IDs for `IdeamTiles` Query tasks.
 */
enum class TilesQueryLogicId : uint32_t {
    LATTICE_CULL_AND_MASK    = 0,
    PIECE_MOVEMENT_RULE_EVAL = 1,
    COUNT                    = 2
};

/**
 * @brief Stable logic IDs for `IdeamTiles` Transform tasks.
 */
enum class TilesTransformLogicId : uint32_t {
    INSTANCE                     = 0,
    BOUNDARY_CLIP_AND_SEAM_STITCH= 1,
    HEXIZE_AND_BORDER_EXTRACT    = 2,
    QUOTIENT_ASTAR_AND_FLOW_FIELD= 3,
    BOARD_SPACE_GENERATE         = 4,
    DUAL_GRAPH_WFC               = 5,
    COUNT                        = 6
};

/**
 * @brief Registers the `"IdeamTiles"` domain pack, UI generators, and runtime task factories
 *        with `ideam::core::IdeamTaskRegistry`.
 */
void register_tiles_task_domain();

/**
 * @brief Clears `"IdeamTiles"` domain callbacks from `ideam::core::IdeamTaskRegistry`
 *        prior to `ideam_spatial` DLL unload.
 */
void unregister_tiles_task_domain();

} // namespace ideam::godot_ext
