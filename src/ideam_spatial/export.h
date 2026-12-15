#pragma once

#include "../ideam_foundation/export.h"

/**
 * @file export.h
 * @brief Cross-DLL symbol visibility macro for ideam_spatial.
 *
 * Tier 1 spatial authoring: Geometry, Mesh, Splines, Surfaces, Tiles, Design, Images, Animation, and Characters.
 *
 * Rules:
 * - Apply IDEAM_SPATIAL_API only to coarse batch entry points, Godot classes, and
 *   cross-DLL interfaces. Keep hot per-element DOD helpers header-only inline.
 * - Never allocate in one DLL and free in another; MemoryManagerDOD in
 *   ideam_foundation exclusively owns master arena allocations.
 */

#if defined(IDEAM_UNIFIED_BUILD)
#define IDEAM_SPATIAL_API
#elif defined(_WIN32) || defined(__CYGWIN__)
#if defined(IDEAM_SPATIAL_EXPORTS)
#define IDEAM_SPATIAL_API __declspec(dllexport)
#else
#define IDEAM_SPATIAL_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define IDEAM_SPATIAL_API __attribute__((visibility("default")))
#else
#define IDEAM_SPATIAL_API
#endif
