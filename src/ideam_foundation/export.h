#pragma once

/**
 * @file export.h
 * @brief Cross-DLL symbol visibility macro for ideam_foundation.
 *
 * Tier 0 root ABI: DOD Memory, Graphs, Core Tasks, GPU Compute, Utilities, UI/Controls, 5-Tier Tools, Gizmos, XR/MR/VR, Tutorials framework, Editor & Project Tools.
 *
 * Rules:
 * - Apply IDEAM_FOUNDATION_API only to coarse batch entry points, Godot classes, and
 *   cross-DLL interfaces. Keep hot per-element DOD helpers header-only inline.
 * - Never allocate in one DLL and free in another; MemoryManagerDOD in
 *   ideam_foundation exclusively owns master arena allocations.
 */

#if defined(IDEAM_UNIFIED_BUILD)
#define IDEAM_FOUNDATION_API
#elif defined(_WIN32) || defined(__CYGWIN__)
#if defined(IDEAM_FOUNDATION_EXPORTS)
#define IDEAM_FOUNDATION_API __declspec(dllexport)
#else
#define IDEAM_FOUNDATION_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define IDEAM_FOUNDATION_API __attribute__((visibility("default")))
#else
#define IDEAM_FOUNDATION_API
#endif
