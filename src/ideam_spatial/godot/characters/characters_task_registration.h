#pragma once

/**
 * @file characters_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamCharacters` (`ideam_spatial`).
 *
 * Registers the `"IdeamCharacters"` `TaskDomainPack` (`3` Transform tasks: QuadLoopSubdivisionAndLOD,
 * SparseMorphSliderEvaluate, SurfaceGarmentRefit) with `IdeamTaskRegistry` at scene init and cleanly
 * detaches factories prior to module unload.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *CHARACTERS_TASK_DOMAIN_NAME   = "IdeamCharacters";
inline constexpr const char *CHARACTERS_TASK_MANIFEST_PATH = "res://addons/ideam_spatial/resources/characters_task_manifest.tres";
inline constexpr int CHARACTERS_TASK_MANIFEST_VERSION      = 1;

/**
 * @brief Stable logic IDs for `IdeamCharacters` Transform tasks.
 */
enum class CharactersTransformLogicId : uint32_t {
    QUAD_LOOP_SUBDIVISION_AND_LOD = 0,
    SPARSE_MORPH_SLIDER_EVALUATE  = 1,
    SURFACE_GARMENT_REFIT         = 2,
    COUNT                         = 3
};

/**
 * @brief Registers the `"IdeamCharacters"` domain pack, UI generators, and runtime task factories.
 */
void register_characters_task_domain();

/**
 * @brief Unregisters `"IdeamCharacters"` callbacks from `ideam::core::IdeamTaskRegistry`.
 */
void unregister_characters_task_domain();

} // namespace ideam::godot_ext
