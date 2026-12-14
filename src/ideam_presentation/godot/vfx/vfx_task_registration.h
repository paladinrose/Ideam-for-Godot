#pragma once

/**
 * @file vfx_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamVFX` (`ideam_presentation`).
 *
 * Registers the `"IdeamVFX"` `TaskDomainPack` (`1` Metadata, `1` Query, `9` Transform = `11`
 * absorbed legacy particle, trail-ribbon, and field/PDE DOD tasks) with `IdeamTaskRegistry`.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *VFX_TASK_DOMAIN_NAME   = "IdeamVFX";
inline constexpr const char *VFX_TASK_MANIFEST_PATH = "res://addons/ideam_presentation/resources/vfx_task_manifest.tres";
inline constexpr int VFX_TASK_MANIFEST_VERSION      = 1;

enum class VfxTransformLogicId : uint32_t {
    GPU_PARTICLES_EMIT_BRIDGE   = 0,
    GRID_DENSITY_SPLAT          = 1,
    PARTICLE_EMITTER_CLAIM      = 2,
    PARTICLE_FIELD_ADVECTION    = 3,
    PARTICLE_LIFETIME_AND_CURVE = 4,
    PARTICLE_TRAIL_RIBBON_GEN   = 5,
    SURFACE_HEAT_ABLATION       = 6,
    SURFACE_WAVE_PDE            = 7,
    VECTOR_FIELD_CURL_NOISE     = 8,
    COUNT                       = 9
};

enum class VfxQueryLogicId : uint32_t {
    PARTICLE_LIFETIME_CULL = 0,
    COUNT                  = 1
};

enum class VfxMetadataLogicId : uint32_t {
    PARTICLE_CAMERA_DEPTH_BUCKET = 0,
    COUNT                        = 1
};

void register_vfx_task_domain();
void unregister_vfx_task_domain();

} // namespace ideam::godot_ext
