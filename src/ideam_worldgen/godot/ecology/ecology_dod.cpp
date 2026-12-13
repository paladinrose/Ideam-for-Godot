#include "godot/ecology/ecology_dod.h"

#include "godot/ecology/ecology_task_registration.h"

namespace ideam::core {

void EcologyDOD::build_ecology_pipeline(
    TaskGraphDOD &r_graph,
    uint32_t p_stage_mask
) {
    (void)r_graph;
    (void)p_stage_mask;
    godot_ext::register_ecology_task_domain();
}

void EcologyDOD::initialize_biosphere_from_seed(
    const EcologySeedProfilePOD &p_seed,
    std::span<const FloraGuildArchetypePOD> p_guild_catalog,
    std::span<EcologicalCellStatePOD> r_out_eco,
    std::span<BiogeochemicalAndTrophicCellPOD> r_out_biogeo
) noexcept {
    EcologyKernelMath::initialize_biosphere_from_seed(
        p_seed,
        p_guild_catalog,
        r_out_eco,
        r_out_biogeo
    );
}

void EcologyDOD::execute_step(
    const EcologySeedProfilePOD &p_seed,
    std::span<const FloraGuildArchetypePOD> p_guild_catalog,
    std::span<EcologicalCellStatePOD> r_eco_cells,
    std::span<BiogeochemicalAndTrophicCellPOD> r_biogeo_cells,
    std::span<EcologyHarvestAndDisturbanceSamplePOD> r_harvest_samples,
    float p_dt_years,
    uint32_t p_stage_mask
) noexcept {
    if ((p_stage_mask & static_cast<uint32_t>(EcologyStageFlags::WHITTAKER_CANOPY_PRODUCTIVITY)) != 0u &&
        p_dt_years > 0.0f) {
        EcologyKernelMath::step_whittaker_niche_and_canopy_npp(
            p_seed, p_guild_catalog, p_dt_years, r_eco_cells, r_biogeo_cells);
    }

    if ((p_stage_mask & static_cast<uint32_t>(EcologyStageFlags::BIOGEOCHEMICAL_SUCCESSION)) != 0u &&
        p_dt_years > 0.0f) {
        EcologyKernelMath::step_biogeochemical_npk_and_succession(
            p_seed, p_guild_catalog, p_dt_years, r_eco_cells, r_biogeo_cells);
    }

    if ((p_stage_mask & static_cast<uint32_t>(EcologyStageFlags::ROTHERMEL_WILDFIRE_DISTURBANCE)) != 0u &&
        p_dt_years > 0.0f) {
        EcologyKernelMath::step_rothermel_wildfire_and_disturbance(
            p_seed, p_guild_catalog, p_dt_years, r_eco_cells, r_biogeo_cells);
    }

    if ((p_stage_mask & static_cast<uint32_t>(EcologyStageFlags::LOTKA_VOLTERRA_TROPHIC_WEB)) != 0u &&
        p_dt_years > 0.0f) {
        EcologyKernelMath::step_lotka_volterra_trophic_web(
            p_seed, p_dt_years, r_eco_cells, r_biogeo_cells);
    }

    if ((p_stage_mask & static_cast<uint32_t>(EcologyStageFlags::HOLDRIDGE_SERAL_PARTITION)) != 0u) {
        EcologyKernelMath::compute_holdridge_and_seral_partition(
            p_seed, r_eco_cells, r_biogeo_cells);
    }

    if ((p_stage_mask & static_cast<uint32_t>(EcologyStageFlags::HARVEST_WILDFIRE_HAZARD_QUERY)) != 0u &&
        !r_harvest_samples.empty()) {
        EcologyKernelMath::evaluate_ecological_harvest_and_hazards(
            p_seed, r_eco_cells, r_biogeo_cells, r_harvest_samples);
    }
}

} // namespace ideam::core
