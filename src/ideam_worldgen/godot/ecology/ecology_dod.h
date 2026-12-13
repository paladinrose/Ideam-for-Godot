#pragma once

/**
 * @file ecology_dod.h
 * @brief Master Data-Oriented Design (DOD) orchestrator for `IdeamEcology` (`ideam_worldgen`).
 */

#include "export.h"
#include "core/ecology/ecology_core.h"
#include "core/ecology/ecology_dod_common.h"
#include "core/ecology/metadata_logic/holdridge_life_zone_and_seral_partition_metadata_logic.h"
#include "core/ecology/query_logic/ecological_harvest_and_wildfire_hazard_query_logic.h"
#include "core/ecology/transform_logic/biogeochemical_nutrient_and_succession_transform_logic.h"
#include "core/ecology/transform_logic/lotka_volterra_trophic_web_transform_logic.h"
#include "core/ecology/transform_logic/rothermel_wildfire_and_disturbance_transform_logic.h"
#include "core/ecology/transform_logic/whittaker_niche_and_canopy_productivity_transform_logic.h"
#include "core/tasks/task_graph_dod.h"

#include <cstdint>
#include <span>

namespace ideam::core {

/**
 * @brief Orchestrates `IdeamEcology` task registration and synchronous multi-stage stepping.
 */
class IDEAM_WORLDGEN_API EcologyDOD {
public:
    using EcologySeedProfilePOD               = ideam::core::EcologySeedProfilePOD;
    using FloraGuildArchetypePOD              = ideam::core::FloraGuildArchetypePOD;
    using EcologicalCellStatePOD              = ideam::core::EcologicalCellStatePOD;
    using BiogeochemicalAndTrophicCellPOD     = ideam::core::BiogeochemicalAndTrophicCellPOD;
    using EcologyHarvestAndDisturbanceSamplePOD = ideam::core::EcologyHarvestAndDisturbanceSamplePOD;

    /** @brief Ensures the `"IdeamEcology"` task domain is registered in `IdeamTaskRegistry`. */
    static void build_ecology_pipeline(
        TaskGraphDOD &r_graph,
        uint32_t p_stage_mask = static_cast<uint32_t>(EcologyStageFlags::ALL_STAGES)
    );

    /** @brief Initializes biosphere cells, soil NPK pools, and multi-guild trophic densities from seed. */
    static void initialize_biosphere_from_seed(
        const EcologySeedProfilePOD &p_seed,
        std::span<const FloraGuildArchetypePOD> p_guild_catalog,
        std::span<EcologicalCellStatePOD> r_out_eco,
        std::span<BiogeochemicalAndTrophicCellPOD> r_out_biogeo
    ) noexcept;

    /** @brief Executes a synchronous step of the selected ecology stages over caller-owned spans. */
    static void execute_step(
        const EcologySeedProfilePOD &p_seed,
        std::span<const FloraGuildArchetypePOD> p_guild_catalog,
        std::span<EcologicalCellStatePOD> r_eco_cells,
        std::span<BiogeochemicalAndTrophicCellPOD> r_biogeo_cells,
        std::span<EcologyHarvestAndDisturbanceSamplePOD> r_harvest_samples,
        float p_dt_years = 0.25f,
        uint32_t p_stage_mask = static_cast<uint32_t>(EcologyStageFlags::ALL_STAGES)
    ) noexcept;
};

} // namespace ideam::core
