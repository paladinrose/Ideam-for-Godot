#include "godot/climatology/climatology_dod.h"

#include "godot/climatology/climatology_task_registration.h"

namespace ideam::core {

void ClimatologyDOD::build_climatology_pipeline(
    TaskGraphDOD &r_graph,
    uint32_t p_stage_mask
) {
    (void)r_graph;
    (void)p_stage_mask;
    godot_ext::register_climatology_task_domain();
}

void ClimatologyDOD::initialize_atmosphere_from_seed(
    const ClimatologySeedProfilePOD &p_seed,
    std::span<const float> p_optional_terrain_elevations_m,
    std::span<AtmosphericColumnCellPOD> r_out_atmo,
    std::span<MoistureAndCloudCellPOD> r_out_moisture,
    std::span<TornadoSupercellVortexPOD> r_out_vortices
) noexcept {
    ClimatologyKernelMath::initialize_atmosphere_from_seed(
        p_seed,
        p_optional_terrain_elevations_m,
        r_out_atmo,
        r_out_moisture,
        r_out_vortices
    );
}

void ClimatologyDOD::execute_step(
    const ClimatologySeedProfilePOD &p_seed,
    std::span<AtmosphericColumnCellPOD> r_atmo_cells,
    std::span<MoistureAndCloudCellPOD> r_moisture_cells,
    std::span<TornadoSupercellVortexPOD> r_vortices,
    std::span<ClimatologyHazardAndBiomeSamplePOD> r_hazards,
    float p_dt_synoptic_sec,
    float p_dt_vortex_sec,
    uint32_t p_stage_mask
) noexcept {
    if ((p_stage_mask & static_cast<uint32_t>(ClimatologyStageFlags::SOLAR_RADIATIVE_PRESSURE)) != 0u &&
        p_dt_synoptic_sec > 0.0f) {
        ClimatologyKernelMath::step_radiative_and_synoptic_pressure(
            p_seed, p_dt_synoptic_sec, r_atmo_cells);
    }

    if ((p_stage_mask & static_cast<uint32_t>(ClimatologyStageFlags::GEOSTROPHIC_OROGRAPHIC_WIND)) != 0u &&
        p_dt_synoptic_sec > 0.0f) {
        ClimatologyKernelMath::step_geostrophic_and_orographic_wind(
            p_seed, p_dt_synoptic_sec, r_atmo_cells);
    }

    if ((p_stage_mask & static_cast<uint32_t>(ClimatologyStageFlags::CLAUSIUS_FOEHN_MICROPHYSICS)) != 0u &&
        p_dt_synoptic_sec > 0.0f) {
        ClimatologyKernelMath::step_thermodynamics_and_microphysics(
            p_seed, p_dt_synoptic_sec, r_atmo_cells, r_moisture_cells);
    }

    if ((p_stage_mask & static_cast<uint32_t>(ClimatologyStageFlags::SUPERCELL_TORNADO_VORTICES)) != 0u &&
        p_dt_vortex_sec > 0.0f) {
        ClimatologyKernelMath::step_convective_cape_and_tornado_vortices(
            p_seed, p_dt_vortex_sec, r_atmo_cells, r_moisture_cells, r_vortices);
    }

    if ((p_stage_mask & static_cast<uint32_t>(ClimatologyStageFlags::KOPPEN_FRONT_PARTITION)) != 0u) {
        ClimatologyKernelMath::compute_koppen_and_air_mass_partition(
            p_seed, r_atmo_cells, r_moisture_cells);
    }

    if ((p_stage_mask & static_cast<uint32_t>(ClimatologyStageFlags::SEVERE_WEATHER_HAZARD_QUERY)) != 0u &&
        !r_hazards.empty()) {
        ClimatologyKernelMath::evaluate_severe_weather_hazards(
            p_seed, r_atmo_cells, r_moisture_cells, r_hazards);
    }
}

} // namespace ideam::core
