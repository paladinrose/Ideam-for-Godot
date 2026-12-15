#pragma once

#include "../ideam_foundation/export.h"
#include "../ideam_spatial/export.h"

/**
 * @file export.h
 * @brief Cross-DLL symbol visibility macro for ideam_presentation.
 *
 * Tier 2 real-time visuals & audio: Materials, Lighting, Cinematography, VFX, and Audio.
 *
 * Rules:
 * - Apply IDEAM_PRESENTATION_API only to coarse batch entry points, Godot classes, and
 *   cross-DLL interfaces. Keep hot per-element DOD helpers header-only inline.
 * - Never allocate in one DLL and free in another; MemoryManagerDOD in
 *   ideam_foundation exclusively owns master arena allocations.
 */

#if defined(IDEAM_UNIFIED_BUILD)
#define IDEAM_PRESENTATION_API
#elif defined(_WIN32) || defined(__CYGWIN__)
#if defined(IDEAM_PRESENTATION_EXPORTS)
#define IDEAM_PRESENTATION_API __declspec(dllexport)
#else
#define IDEAM_PRESENTATION_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define IDEAM_PRESENTATION_API __attribute__((visibility("default")))
#else
#define IDEAM_PRESENTATION_API
#endif
