#include "godot/vfx/vfx_task_registration.h"

#include "core/vfx/metadata_logic/particle_camera_depth_bucket_metadata_logic.h"
#include "core/vfx/query_logic/particle_lifetime_cull_query_logic.h"
#include "core/vfx/transform_logic/gpu_particles_emit_bridge_transform_logic.h"
#include "core/vfx/transform_logic/grid_density_splat_transform_logic.h"
#include "core/vfx/transform_logic/particle_emitter_claim_transform_logic.h"
#include "core/vfx/transform_logic/particle_field_advection_transform_logic.h"
#include "core/vfx/transform_logic/particle_lifetime_and_curve_transform_logic.h"
#include "core/vfx/transform_logic/particle_trail_ribbon_generate_transform_logic.h"
#include "core/vfx/transform_logic/surface_heat_ablation_transform_logic.h"
#include "core/vfx/transform_logic/surface_wave_pde_transform_logic.h"
#include "core/vfx/transform_logic/vector_field_curl_noise_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_vfx_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ParticleLifetimeCullQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(VfxQueryLogicId::PARTICLE_LIFETIME_CULL)
    );
}

void generate_vfx_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<GPUParticlesEmitBridgeTransformLogic<>>(
        r_out, static_cast<uint32_t>(VfxTransformLogicId::GPU_PARTICLES_EMIT_BRIDGE)
    );
    detail::populate_logic_ui_entry<GridDensitySplatTransformLogic<>>(
        r_out, static_cast<uint32_t>(VfxTransformLogicId::GRID_DENSITY_SPLAT)
    );
    detail::populate_logic_ui_entry<ParticleEmitterClaimTransformLogic<>>(
        r_out, static_cast<uint32_t>(VfxTransformLogicId::PARTICLE_EMITTER_CLAIM)
    );
    detail::populate_logic_ui_entry<ParticleFieldAdvectionTransformLogic<>>(
        r_out, static_cast<uint32_t>(VfxTransformLogicId::PARTICLE_FIELD_ADVECTION)
    );
    detail::populate_logic_ui_entry<ParticleLifetimeAndCurveTransformLogic<>>(
        r_out, static_cast<uint32_t>(VfxTransformLogicId::PARTICLE_LIFETIME_AND_CURVE)
    );
    detail::populate_logic_ui_entry<ParticleTrailRibbonGenerateTransformLogic<>>(
        r_out, static_cast<uint32_t>(VfxTransformLogicId::PARTICLE_TRAIL_RIBBON_GEN)
    );
    detail::populate_logic_ui_entry<SurfaceHeatAblationTransformLogic<>>(
        r_out, static_cast<uint32_t>(VfxTransformLogicId::SURFACE_HEAT_ABLATION)
    );
    detail::populate_logic_ui_entry<SurfaceWavePDETransformLogic<>>(
        r_out, static_cast<uint32_t>(VfxTransformLogicId::SURFACE_WAVE_PDE)
    );
    detail::populate_logic_ui_entry<VectorFieldCurlNoiseTransformLogic<>>(
        r_out, static_cast<uint32_t>(VfxTransformLogicId::VECTOR_FIELD_CURL_NOISE)
    );
}

void generate_vfx_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ParticleCameraDepthBucketMetadataLogic<>>(
        r_out, static_cast<uint32_t>(VfxMetadataLogicId::PARTICLE_CAMERA_DEPTH_BUCKET)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_vfx_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<VfxTransformLogicId>(p_logic_id)) {
        case VfxTransformLogicId::GPU_PARTICLES_EMIT_BRIDGE:
            if (type_id == MemoryTypes::COLOR) {
                return detail::make_transform_task<GPUParticlesEmitBridgeTransformLogic<godot::Color>>();
            }
            return detail::make_transform_task<GPUParticlesEmitBridgeTransformLogic<godot::Vector3>>();
        case VfxTransformLogicId::GRID_DENSITY_SPLAT:
            if (type_id == MemoryTypes::INT32) {
                return detail::make_transform_task<GridDensitySplatTransformLogic<int32_t>>();
            }
            return detail::make_transform_task<GridDensitySplatTransformLogic<float>>();
        case VfxTransformLogicId::PARTICLE_EMITTER_CLAIM:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<ParticleEmitterClaimTransformLogic<float>>();
            }
            if (type_id == MemoryTypes::VECTOR2) {
                return detail::make_transform_task<ParticleEmitterClaimTransformLogic<godot::Vector2>>();
            }
            return detail::make_transform_task<ParticleEmitterClaimTransformLogic<godot::Vector3>>();
        case VfxTransformLogicId::PARTICLE_FIELD_ADVECTION:
            return detail::make_transform_task<ParticleFieldAdvectionTransformLogic<godot::Vector3>>();
        case VfxTransformLogicId::PARTICLE_LIFETIME_AND_CURVE:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<ParticleLifetimeAndCurveTransformLogic<float>>();
            }
            if (type_id == MemoryTypes::COLOR) {
                return detail::make_transform_task<ParticleLifetimeAndCurveTransformLogic<godot::Color>>();
            }
            return detail::make_transform_task<ParticleLifetimeAndCurveTransformLogic<godot::Vector2>>();
        case VfxTransformLogicId::PARTICLE_TRAIL_RIBBON_GEN:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<ParticleTrailRibbonGenerateTransformLogic<float>>();
            }
            if (type_id == MemoryTypes::VECTOR2) {
                return detail::make_transform_task<ParticleTrailRibbonGenerateTransformLogic<godot::Vector2>>();
            }
            return detail::make_transform_task<ParticleTrailRibbonGenerateTransformLogic<godot::Vector3>>();
        case VfxTransformLogicId::SURFACE_HEAT_ABLATION:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<SurfaceHeatAblationTransformLogic<float>>();
            }
            return detail::make_transform_task<SurfaceHeatAblationTransformLogic<godot::Vector3>>();
        case VfxTransformLogicId::SURFACE_WAVE_PDE:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<SurfaceWavePDETransformLogic<float>>();
            }
            if (type_id == MemoryTypes::VECTOR2) {
                return detail::make_transform_task<SurfaceWavePDETransformLogic<godot::Vector2>>();
            }
            return detail::make_transform_task<SurfaceWavePDETransformLogic<godot::Vector3>>();
        case VfxTransformLogicId::VECTOR_FIELD_CURL_NOISE:
            return detail::make_transform_task<VectorFieldCurlNoiseTransformLogic<godot::Vector3>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_vfx_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<VfxQueryLogicId>(p_logic_id)) {
        case VfxQueryLogicId::PARTICLE_LIFETIME_CULL:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_query_task<ParticleLifetimeCullQueryLogic<float>>(p_op_id);
            }
            return detail::make_query_task<ParticleLifetimeCullQueryLogic<godot::Vector2>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_vfx_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<VfxMetadataLogicId>(p_logic_id)) {
        case VfxMetadataLogicId::PARTICLE_CAMERA_DEPTH_BUCKET:
            return detail::make_metadata_task<ParticleCameraDepthBucketMetadataLogic<godot::Vector3>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_vfx_task_domain() {
    detail::register_spatial_task_domain(
        VFX_TASK_DOMAIN_NAME,
        "VFX",
        VFX_TASK_MANIFEST_PATH,
        VFX_TASK_MANIFEST_VERSION,
        &generate_vfx_query_ui,
        &generate_vfx_transform_ui,
        &generate_vfx_metadata_ui,
        &create_vfx_transform_task,
        &create_vfx_query_task,
        &create_vfx_metadata_task
    );
}

void unregister_vfx_task_domain() {
    detail::unregister_spatial_task_domain(VFX_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
