#pragma once

/**
 * @file lighting_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamLighting` (`ideam_presentation`).
 *
 * Registers the `"IdeamLighting"` `TaskDomainPack` (`4` Transform, `1` Query, `1` Metadata = `6` DOD
 * light clustering, importance culling, modulator stepping, `RenderingServer` sync, `std430` SSBO
 * packing, and L2 SH GI probe tasks) with `IdeamTaskRegistry` at scene init.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *LIGHTING_TASK_DOMAIN_NAME   = "IdeamLighting";
inline constexpr const char *LIGHTING_TASK_MANIFEST_PATH = "res://addons/ideam_presentation/resources/lighting_task_manifest.tres";
inline constexpr int LIGHTING_TASK_MANIFEST_VERSION      = 1;

enum class LightingTransformLogicId : uint32_t {
    LIGHT_MODULATOR_STEP   = 0,
    LIGHT_SERVER_SYNC      = 1,
    LIGHT_STD430_PACK      = 2,
    LIGHT_PROBE_SH_BAKE    = 3,
    COUNT                  = 4
};

enum class LightingQueryLogicId : uint32_t {
    LIGHT_IMPORTANCE_CULL = 0,
    COUNT                 = 1
};

enum class LightingMetadataLogicId : uint32_t {
    LIGHT_CLUSTER_PARTITION = 0,
    COUNT                   = 1
};

void register_lighting_task_domain();
void unregister_lighting_task_domain();

} // namespace ideam::godot_ext
