#pragma once

#include "../ideam_foundation/export.h"
#include "../ideam_runtime_sim/export.h"

/**
 * @file export.h
 * @brief Cross-DLL symbol visibility macro for ideam_narrative_ai.
 *
 * Tier 3 narrative, linguistics & agents: Linguistics, Minds, Narratives, and Communications.
 *
 * Rules:
 * - Apply IDEAM_NARRATIVE_AI_API only to coarse batch entry points, Godot classes, and
 *   cross-DLL interfaces. Keep hot per-element DOD helpers header-only inline.
 * - Never allocate in one DLL and free in another; MemoryManagerDOD in
 *   ideam_foundation exclusively owns master arena allocations.
 */

#if defined(IDEAM_UNIFIED_BUILD)
#define IDEAM_NARRATIVE_AI_API
#elif defined(_WIN32) || defined(__CYGWIN__)
#if defined(IDEAM_NARRATIVE_AI_EXPORTS)
#define IDEAM_NARRATIVE_AI_API __declspec(dllexport)
#else
#define IDEAM_NARRATIVE_AI_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define IDEAM_NARRATIVE_AI_API __attribute__((visibility("default")))
#else
#define IDEAM_NARRATIVE_AI_API
#endif
