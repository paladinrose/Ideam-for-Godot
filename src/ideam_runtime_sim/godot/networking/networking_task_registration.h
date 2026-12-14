#pragma once

/**
 * @file networking_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamNetworking` (`ideam_runtime_sim`).
 *
 * Registers the `"IdeamNetworking"` `TaskDomainPack` (5 Transform, 2 Query, 1 Metadata = 8 DOD
 * replication, delta-pack, rollback, interpolation, and desync verification tasks) with
 * `IdeamTaskRegistry` at scene init and cleanly detaches factories prior to module unload.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *NETWORKING_TASK_DOMAIN_NAME   = "IdeamNetworking";
inline constexpr const char *NETWORKING_TASK_MANIFEST_PATH = "res://addons/ideam_runtime_sim/resources/networking_task_manifest.tres";
inline constexpr int NETWORKING_TASK_MANIFEST_VERSION      = 1;

enum class NetworkingTransformLogicId : uint32_t {
    DIRTY_BITSET_DIFF   = 0,
    DELTA_PACK          = 1,
    DELTA_UNPACK        = 2,
    ROLLBACK_SNAPSHOT   = 3,
    STATE_INTERPOLATE   = 4,
    COUNT               = 5
};

enum class NetworkingQueryLogicId : uint32_t {
    DIRTY_ENTITY  = 0,
    DESYNC_VERIFY = 1,
    COUNT         = 2
};

enum class NetworkingMetadataLogicId : uint32_t {
    INTEREST_PARTITION = 0,
    COUNT              = 1
};

void register_networking_task_domain();
void unregister_networking_task_domain();

} // namespace ideam::godot_ext
