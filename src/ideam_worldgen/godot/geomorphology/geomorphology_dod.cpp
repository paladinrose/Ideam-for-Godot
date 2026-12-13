#include "godot/geomorphology/geomorphology_dod.h"

#include "godot/geomorphology/geomorphology_task_registration.h"

namespace ideam::core {

void GeomorphologyDOD::build_geomorphology_pipeline(
    TaskGraphDOD &r_graph,
    uint32_t p_stage_mask
) {
    (void)r_graph;
    (void)p_stage_mask;
    godot_ext::register_geomorphology_task_domain();
}

void GeomorphologyDOD::initialize_world_from_seed(
    const GeomorphologySeedProfilePOD &p_seed,
    std::span<const LithologyArchetypePOD> p_catalog,
    std::span<TectonicPlatePOD> r_out_plates,
    std::span<CrustalTectonicCellPOD> r_out_crust,
    std::span<StratigraphicColumnPOD> r_out_strata,
    std::span<HydrologyCellStatePOD> r_out_hydrology
) noexcept {
    GeomorphologyKernelMath::generate_tectonic_plates(p_seed, r_out_plates);
    GeomorphologyKernelMath::initialize_crust_and_stratigraphy(
        p_seed,
        r_out_plates,
        p_catalog,
        r_out_crust,
        r_out_strata,
        r_out_hydrology
    );
    GeomorphologyKernelMath::compute_d8_drainage_and_strahler(
        p_seed,
        r_out_strata,
        r_out_hydrology
    );
}

void GeomorphologyDOD::execute_step(
    const GeomorphologySeedProfilePOD &p_seed,
    std::span<const LithologyArchetypePOD> p_catalog,
    std::span<const TectonicPlatePOD> p_plates,
    std::span<CrustalTectonicCellPOD> r_crust,
    std::span<StratigraphicColumnPOD> r_strata,
    std::span<HydrologyCellStatePOD> r_hydrology,
    std::span<GeomorphicHazardSamplePOD> r_hazards,
    float p_dt_geological_myr,
    float p_dt_hydrological_sec,
    float p_uniform_precipitation_rate,
    uint32_t p_stage_mask
) noexcept {
    if ((p_stage_mask & static_cast<uint32_t>(GeomorphologyStageFlags::TECTONIC_UPLIFT)) != 0u &&
        p_dt_geological_myr > 0.0f) {
        GeomorphologyKernelMath::step_tectonic_uplift_and_isostasy(
            p_seed,
            p_plates,
            p_catalog,
            p_dt_geological_myr,
            r_crust,
            r_strata
        );
    }

    if ((p_stage_mask & static_cast<uint32_t>(GeomorphologyStageFlags::SHALLOW_WATER_HYDRO)) != 0u &&
        p_dt_hydrological_sec > 0.0f) {
        GeomorphologyKernelMath::step_shallow_water_pipe_hydrology(
            p_seed,
            r_strata,
            {},
            p_uniform_precipitation_rate,
            p_dt_hydrological_sec,
            r_hydrology
        );
    }

    if ((p_stage_mask & static_cast<uint32_t>(GeomorphologyStageFlags::FLUVIAL_TALUS_EROSION)) != 0u &&
        p_dt_hydrological_sec > 0.0f) {
        GeomorphologyKernelMath::step_stream_power_and_talus_erosion(
            p_seed,
            p_catalog,
            p_dt_hydrological_sec,
            r_crust,
            r_strata,
            r_hydrology
        );
    }

    if ((p_stage_mask & static_cast<uint32_t>(GeomorphologyStageFlags::KARST_PEDOGENESIS)) != 0u &&
        p_dt_hydrological_sec > 0.0f) {
        GeomorphologyKernelMath::step_groundwater_karst_and_pedogenesis(
            p_seed,
            p_catalog,
            p_dt_hydrological_sec,
            r_strata,
            r_hydrology
        );
    }

    if ((p_stage_mask & static_cast<uint32_t>(GeomorphologyStageFlags::DRAINAGE_STRAHLER)) != 0u) {
        GeomorphologyKernelMath::compute_d8_drainage_and_strahler(
            p_seed,
            r_strata,
            r_hydrology
        );
    }

    if ((p_stage_mask & static_cast<uint32_t>(GeomorphologyStageFlags::HAZARD_RESOURCE_QUERY)) != 0u &&
        !r_hazards.empty()) {
        GeomorphologyKernelMath::evaluate_hazards_and_resource_veins(
            p_seed,
            r_crust,
            r_strata,
            r_hydrology,
            r_hazards
        );
    }
}

} // namespace ideam::core
