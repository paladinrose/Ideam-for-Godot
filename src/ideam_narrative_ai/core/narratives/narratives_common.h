#pragma once

/**
 * @file narratives_common.h
 * @brief Pure C++26 DOD constants, task domain IDs, and hashing utilities for `IdeamNarratives`.
 *
 * Strictly isolated from `godot_cpp` so pure C++26 code can consume these definitions
 * with zero Godot variant/object coupling.
 */

#include <cstdint>
#include <string_view>

namespace ideam::core {

// ============================================================================
// Task Domain Registry Constants & Compile-Time Task Logic Coordinates
// ============================================================================

inline constexpr const char *NARRATIVES_TASK_DOMAIN_NAME   = "IdeamNarratives";
inline constexpr const char *NARRATIVES_TASK_MANIFEST_PATH = "res://addons/ideam_narrative_ai/narratives/narratives_task_manifest.tres";
inline constexpr int NARRATIVES_TASK_MANIFEST_VERSION      = 2;

/** @brief Compile-time logic IDs for `IdeamNarratives` Metadata tasks. */
enum class NarrativesMetadataLogicID : uint32_t {
    CausalDependencyDepth = 0,
    StoryArcIslandCluster,
    Count
};

/** @brief Compile-time logic IDs for `IdeamNarratives` Query tasks. */
enum class NarrativesQueryLogicID : uint32_t {
    LocationOccupancy = 0,
    NarremeConditionBitmask,
    RelationshipGraphTraversal,
    Count
};

/** @brief Compile-time logic IDs for `IdeamNarratives` Transform tasks. */
enum class NarrativesTransformLogicID : uint32_t {
    CausalConditionWavePropagate = 0,
    CharacterGoalPlotSync,
    GameplayConditionBridge,
    IncidentStatusResolve,
    NarrativeConditionEvaluate,
    NarrativeResourceCommit,
    NarremeLocationTransfer,
    NarremeSymbolicSimilarity,
    PlotStatusEvaluate,
    RoleBestFitAssignment,
    SymbolicReferenceResolve,
    Count
};

/**
 * @brief Computes a deterministic 64-bit FNV-1a hash for interning narrative names/tokens.
 * @param p_str Input UTF-8 string view.
 * @return 64-bit FNV-1a hash digest.
 */
[[nodiscard]] inline constexpr uint64_t fnv1a_hash64_narratives(std::string_view p_str) noexcept {
    uint64_t hash = 14695981039346656037ULL;
    for (char c : p_str) {
        hash ^= static_cast<uint8_t>(c);
        hash *= 1099511628211ULL;
    }
    return hash;
}

} // namespace ideam::core
