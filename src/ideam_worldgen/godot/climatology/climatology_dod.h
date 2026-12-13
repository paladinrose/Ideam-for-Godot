#pragma once

/**
 * @file climatology_dod.h
 * @brief Master Data-Oriented Design (DOD) orchestrator for `IdeamClimatology` (`ideam_worldgen`).
 */

#include "export.h"
#include "core/climatology/climatology_core.h"
#include "core/climatology/climatology_dod_common.h"
#include "core/climatology/metadata_logic/koppen_and_air_mass_front_partition_metadata_logic.h"
#include "core/climatology/query_logic/severe_weather_and_vortex_hazard_query_logic.h"
#include "core/climatology/transform_logic/clausius_clapeyron_and_foehn_microphysics_transform_logic.h"
#include "core/climatology/transform_logic/geostrophic_and_orographic_wind_transform_logic.h"
#include "core/climatology/transform_logic/solar_radiative_and_synoptic_pressure_transform_logic.h"
#include "core/climatology/transform_logic/supercell_mesocyclone_and_tornado_vortex_transform_logic.h"
#include "core/tasks/task_graph_dod.h"

#include <cstdint>
#include <span>

namespace ideam::core {

/**
 * @brief Orchestrates `IdeamClimatology` task registration and synchronous multi-stage stepping.
 */
class IDEAM_WORLDGEN_API ClimatologyDOD {
public:
    using ClimatologySeedProfilePOD          = ideam::core::ClimatologySeedProfilePOD;
    using AtmosphericColumnCellPOD           = ideam::core::AtmosphericColumnCellPOD;
    using MoistureAndCloudCellPOD            = ideam::core::MoistureAndCloudCellPOD;
    using TornadoSupercellVortexPOD          = ideam::core::TornadoSupercellVortexPOD;
    using ClimatologyHazardAndBiomeSamplePOD = ideam::core::ClimatologyHazardAndBiomeSamplePOD;

    /** @brief Ensures the `"IdeamClimatology"` task domain is registered in `IdeamTaskRegistry`. */
    static void build_climatology_pipeline(
        TaskGraphDOD &r_graph,
        uint32_t p_stage_mask = static_cast<uint32_t>(ClimatologyStageFlags::ALL_STAGES)
    );

    /** @brief Initializes atmospheric columns, moisture/cloud states, and tornado vortices from seed. */
    static void initialize_atmosphere_from_seed(
        const ClimatologySeedProfilePOD &p_seed,
        std::span<const float> p_optional_terrain_elevations_m,
        std::span<AtmosphericColumnCellPOD> r_out_atmo,
        std::span<MoistureAndCloudCellPOD> r_out_moisture,
        std::span<TornadoSupercellVortexPOD> r_out_vortices
    ) noexcept;

    /** @brief Executes a synchronous step of the selected climatology stages over caller-owned spans. */
    static void execute_step(
        const ClimatologySeedProfilePOD &p_seed,
        std::span<AtmosphericColumnCellPOD> r_atmo_cells,
        std::span<MoistureAndCloudCellPOD> r_moisture_cells,
        std::span<TornadoSupercellVortexPOD> r_vortices,
        std::span<ClimatologyHazardAndBiomeSamplePOD> r_hazards,
        float p_dt_synoptic_sec = 30.0f,
        float p_dt_vortex_sec = 10.0f,
        uint32_t p_stage_mask = static_cast<uint32_t>(ClimatologyStageFlags::ALL_STAGES)
    ) noexcept;
};

} // namespace ideam::core
