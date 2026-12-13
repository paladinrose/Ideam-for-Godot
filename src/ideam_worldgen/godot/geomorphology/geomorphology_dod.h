#pragma once

/**
 * @file geomorphology_dod.h
 * @brief Master Data-Oriented Design (DOD) orchestrator for the `IdeamGeomorphology` domain
 *        (`src/ideam_worldgen/godot/geomorphology/`).
 *
 * Wraps the 6 core geomorphology tasks (`GEO_T1..T4`, `GEO_M1`, `GEO_Q1`) and exposes
 * both `TaskGraphDOD` registration and synchronous span-driven simulation stepping for
 * crustal uplift, 2D virtual-pipe hydrology, stream-power/talus erosion, karst/pedogenesis,
 * D8 drainage basin / Strahler partitioning, and hazard/resource vein queries.
 */

#include "export.h"
#include "core/geomorphology/geomorphology_core.h"
#include "core/geomorphology/geomorphology_dod_common.h"
#include "core/geomorphology/metadata_logic/drainage_basin_and_strahler_partition_metadata_logic.h"
#include "core/geomorphology/query_logic/geomorphic_hazard_and_resource_vein_query_logic.h"
#include "core/geomorphology/transform_logic/groundwater_karst_and_pedogenesis_transform_logic.h"
#include "core/geomorphology/transform_logic/shallow_water_pipe_hydrology_transform_logic.h"
#include "core/geomorphology/transform_logic/stream_power_and_talus_erosion_transform_logic.h"
#include "core/geomorphology/transform_logic/tectonic_uplift_and_orogeny_transform_logic.h"
#include "core/tasks/task_graph_dod.h"

#include <cstdint>
#include <span>

namespace ideam::core {

/**
 * @brief DOD orchestrator for `IdeamGeomorphology` pipeline registration and synchronous span stepping.
 */
class IDEAM_WORLDGEN_API GeomorphologyDOD {
public:
    using GeomorphologySeedProfilePOD = ideam::core::GeomorphologySeedProfilePOD;
    using LithologyArchetypePOD       = ideam::core::LithologyArchetypePOD;
    using StratigraphicColumnPOD      = ideam::core::StratigraphicColumnPOD;
    using TectonicPlatePOD            = ideam::core::TectonicPlatePOD;
    using CrustalTectonicCellPOD      = ideam::core::CrustalTectonicCellPOD;
    using HydrologyCellStatePOD       = ideam::core::HydrologyCellStatePOD;
    using GeomorphicHazardSamplePOD   = ideam::core::GeomorphicHazardSamplePOD;

    /**
     * @brief Registers the `IdeamGeomorphology` task domain pack so `TaskGraphDOD` can instantiate its tasks.
     * @param r_graph Target `TaskGraphDOD` reference.
     * @param p_stage_mask Bitmask of `GeomorphologyStageFlags` selecting active pipeline stages.
     */
    static void build_geomorphology_pipeline(
        TaskGraphDOD &r_graph,
        uint32_t p_stage_mask = static_cast<uint32_t>(GeomorphologyStageFlags::ALL_STAGES)
    );

    /**
     * @brief Deterministically initializes plates, crust, stratigraphic columns, and D8 drainage from seed.
     * @param p_seed Seed configuration profile.
     * @param p_catalog Lithology archetype catalog.
     * @param r_out_plates Output tectonic plate span.
     * @param r_out_crust Output crustal cell span.
     * @param r_out_strata Output stratigraphic column span.
     * @param r_out_hydrology Output hydrology state span.
     */
    static void initialize_world_from_seed(
        const GeomorphologySeedProfilePOD &p_seed,
        std::span<const LithologyArchetypePOD> p_catalog,
        std::span<TectonicPlatePOD> r_out_plates,
        std::span<CrustalTectonicCellPOD> r_out_crust,
        std::span<StratigraphicColumnPOD> r_out_strata,
        std::span<HydrologyCellStatePOD> r_out_hydrology
    ) noexcept;

    /**
     * @brief Executes a synchronous step of the selected geomorphology stages over raw spans.
     * @param p_seed Seed configuration profile.
     * @param p_catalog Lithology archetype catalog.
     * @param p_plates Tectonic plate catalog.
     * @param r_crust Crustal cell span.
     * @param r_strata Stratigraphic column span.
     * @param r_hydrology Hydrology state span.
     * @param r_hazards Hazard/resource sample span.
     * @param p_dt_geological_myr Geological timestep in millions of years.
     * @param p_dt_hydrological_sec Hydrological timestep in seconds.
     * @param p_uniform_precipitation_rate Uniform rainfall rate (m/s).
     * @param p_stage_mask Bitmask of `GeomorphologyStageFlags` selecting stages to run.
     */
    static void execute_step(
        const GeomorphologySeedProfilePOD &p_seed,
        std::span<const LithologyArchetypePOD> p_catalog,
        std::span<const TectonicPlatePOD> p_plates,
        std::span<CrustalTectonicCellPOD> r_crust,
        std::span<StratigraphicColumnPOD> r_strata,
        std::span<HydrologyCellStatePOD> r_hydrology,
        std::span<GeomorphicHazardSamplePOD> r_hazards,
        float p_dt_geological_myr = 0.02f,
        float p_dt_hydrological_sec = 0.25f,
        float p_uniform_precipitation_rate = 0.015f,
        uint32_t p_stage_mask = static_cast<uint32_t>(GeomorphologyStageFlags::ALL_STAGES)
    ) noexcept;
};

} // namespace ideam::core
