#pragma once

#include "../ideam_foundation/export.h"
#include "../ideam_spatial/export.h"

/**
 * @file export.h
 * @brief Cross-DLL symbol visibility macro for ideam_worldgen.
 *
 * Tier 2 procedural worlds & earth systems: Procedural Generation, WFC, Geomorphology, Climatology, Ecology, Cymatics, Quantum Darwinism, and World Streaming.
 *
 * Rules:
 * - Apply IDEAM_WORLDGEN_API only to coarse batch entry points, Godot classes, and
 *   cross-DLL interfaces. Keep hot per-element DOD helpers header-only inline.
 * - Never allocate in one DLL and free in another; MemoryManagerDOD in
 *   ideam_foundation exclusively owns master arena allocations.
 */

#if defined(IDEAM_UNIFIED_BUILD)
#define IDEAM_WORLDGEN_API
#elif defined(_WIN32) || defined(__CYGWIN__)
#if defined(IDEAM_WORLDGEN_EXPORTS)
#define IDEAM_WORLDGEN_API __declspec(dllexport)
#else
#define IDEAM_WORLDGEN_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define IDEAM_WORLDGEN_API __attribute__((visibility("default")))
#else
#define IDEAM_WORLDGEN_API
#endif
