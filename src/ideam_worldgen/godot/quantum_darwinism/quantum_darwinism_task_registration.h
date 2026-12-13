#pragma once

/**
 * @file quantum_darwinism_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamQuantumDarwinism` (`ideam_worldgen`).
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *QUANTUM_DARWINISM_TASK_DOMAIN_NAME   = "IdeamQuantumDarwinism";
inline constexpr const char *QUANTUM_DARWINISM_TASK_MANIFEST_PATH = "res://addons/ideam_worldgen/resources/quantum_darwinism_task_manifest.tres";
inline constexpr int QUANTUM_DARWINISM_TASK_MANIFEST_VERSION      = 1;

/** @brief Stable logic IDs for `IdeamQuantumDarwinism` Metadata tasks. */
enum class QuantumDarwinismMetadataLogicId : uint32_t {
    CONFLICT_HORIZON_BOX_PARTITION = 0,
    COUNT                          = 1
};

/** @brief Stable logic IDs for `IdeamQuantumDarwinism` Query tasks. */
enum class QuantumDarwinismQueryLogicId : uint32_t {
    POINTER_STATE_EINSELECTION = 0,
    COUNT                      = 1
};

/** @brief Stable logic IDs for `IdeamQuantumDarwinism` Transform tasks. */
enum class QuantumDarwinismTransformLogicId : uint32_t {
    COHERENCE_CASCADE_RELAX_AND_PROPAGATE = 0,
    OUTWARD_WAVEFRONT_EINSELECTION        = 1,
    CHANNEL_TO_TOKEN_PROJECTION           = 2,
    COUNT                                 = 3
};

/** @brief Registers the `"IdeamQuantumDarwinism"` domain pack, UI generators, and runtime task factories. */
void register_quantum_darwinism_task_domain();

/** @brief Unregisters `"IdeamQuantumDarwinism"` callbacks from `ideam::core::IdeamTaskRegistry`. */
void unregister_quantum_darwinism_task_domain();

} // namespace ideam::godot_ext
