#include "godot/cymatics/cymatics_task_registration.h"

#include "core/cymatics/metadata_logic/acoustic_shadow_zone_metadata_logic.h"
#include "core/cymatics/transform_logic/acoustic_directional_sector_reduce_transform_logic.h"
#include "core/cymatics/transform_logic/acoustic_wave_propagation_transform_logic.h"
#include "core/cymatics/transform_logic/cymatic_chladni_modal_field_transform_logic.h"
#include "core/cymatics/transform_logic/cymatic_mesh_resonance_transform_logic.h"
#include "core/cymatics/transform_logic/cymatic_particle_nodal_drift_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_cymatics_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<AcousticShadowZoneMetadataLogic<>>(
        r_out, static_cast<uint32_t>(CymaticsMetadataLogicId::ACOUSTIC_SHADOW_ZONE)
    );
}

void generate_cymatics_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<AcousticWavePropagationTransformLogic<>>(
        r_out, static_cast<uint32_t>(CymaticsTransformLogicId::ACOUSTIC_WAVE_PROPAGATION)
    );
    detail::populate_logic_ui_entry<CymaticChladniModalFieldTransformLogic<>>(
        r_out, static_cast<uint32_t>(CymaticsTransformLogicId::CYMATIC_CHLADNI_MODAL_FIELD)
    );
    detail::populate_logic_ui_entry<CymaticParticleNodalDriftTransformLogic<>>(
        r_out, static_cast<uint32_t>(CymaticsTransformLogicId::CYMATIC_PARTICLE_NODAL_DRIFT)
    );
    detail::populate_logic_ui_entry<CymaticMeshResonanceTransformLogic<>>(
        r_out, static_cast<uint32_t>(CymaticsTransformLogicId::CYMATIC_MESH_RESONANCE)
    );
    detail::populate_logic_ui_entry<AcousticDirectionalSectorReduceTransformLogic<>>(
        r_out, static_cast<uint32_t>(CymaticsTransformLogicId::ACOUSTIC_DIRECTIONAL_SECTOR_REDUCE)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_cymatics_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<CymaticsMetadataLogicId>(p_logic_id)) {
        case CymaticsMetadataLogicId::ACOUSTIC_SHADOW_ZONE:
            return detail::make_metadata_task<AcousticShadowZoneMetadataLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_cymatics_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<CymaticsTransformLogicId>(p_logic_id)) {
        case CymaticsTransformLogicId::ACOUSTIC_WAVE_PROPAGATION:
            return detail::make_transform_task<AcousticWavePropagationTransformLogic<>>();
        case CymaticsTransformLogicId::CYMATIC_CHLADNI_MODAL_FIELD:
            return detail::make_transform_task<CymaticChladniModalFieldTransformLogic<>>();
        case CymaticsTransformLogicId::CYMATIC_PARTICLE_NODAL_DRIFT:
            return detail::make_transform_task<CymaticParticleNodalDriftTransformLogic<>>();
        case CymaticsTransformLogicId::CYMATIC_MESH_RESONANCE:
            return detail::make_transform_task<CymaticMeshResonanceTransformLogic<>>();
        case CymaticsTransformLogicId::ACOUSTIC_DIRECTIONAL_SECTOR_REDUCE:
            return detail::make_transform_task<AcousticDirectionalSectorReduceTransformLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_cymatics_task_domain() {
    detail::register_spatial_task_domain(
        CYMATICS_TASK_DOMAIN_NAME,
        "Cymatics",
        CYMATICS_TASK_MANIFEST_PATH,
        CYMATICS_TASK_MANIFEST_VERSION,
        nullptr,
        &generate_cymatics_transform_ui,
        &generate_cymatics_metadata_ui,
        &create_cymatics_transform_task,
        nullptr,
        &create_cymatics_metadata_task
    );
}

void unregister_cymatics_task_domain() {
    detail::unregister_spatial_task_domain(CYMATICS_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
