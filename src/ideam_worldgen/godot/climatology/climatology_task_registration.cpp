#include "godot/climatology/climatology_task_registration.h"

#include "core/climatology/metadata_logic/koppen_and_air_mass_front_partition_metadata_logic.h"
#include "core/climatology/query_logic/severe_weather_and_vortex_hazard_query_logic.h"
#include "core/climatology/transform_logic/clausius_clapeyron_and_foehn_microphysics_transform_logic.h"
#include "core/climatology/transform_logic/geostrophic_and_orographic_wind_transform_logic.h"
#include "core/climatology/transform_logic/solar_radiative_and_synoptic_pressure_transform_logic.h"
#include "core/climatology/transform_logic/supercell_mesocyclone_and_tornado_vortex_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_climatology_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<KoppenAndAirMassFrontPartitionMetadataLogic<>>(
        r_out, static_cast<uint32_t>(ClimatologyMetadataLogicId::KOPPEN_AND_AIR_MASS_FRONT_PARTITION)
    );
}

void generate_climatology_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<SevereWeatherAndVortexHazardQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(ClimatologyQueryLogicId::SEVERE_WEATHER_AND_VORTEX_HAZARD)
    );
}

void generate_climatology_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<SolarRadiativeAndSynopticPressureTransformLogic<>>(
        r_out, static_cast<uint32_t>(ClimatologyTransformLogicId::SOLAR_RADIATIVE_AND_SYNOPTIC_PRESSURE)
    );
    detail::populate_logic_ui_entry<GeostrophicAndOrographicWindTransformLogic<>>(
        r_out, static_cast<uint32_t>(ClimatologyTransformLogicId::GEOSTROPHIC_AND_OROGRAPHIC_WIND)
    );
    detail::populate_logic_ui_entry<ClausiusClapeyronAndFoehnMicrophysicsTransformLogic<>>(
        r_out, static_cast<uint32_t>(ClimatologyTransformLogicId::CLAUSIUS_CLAPEYRON_AND_FOEHN_MICROPHYSICS)
    );
    detail::populate_logic_ui_entry<SupercellMesocycloneAndTornadoVortexTransformLogic<>>(
        r_out, static_cast<uint32_t>(ClimatologyTransformLogicId::SUPERCELL_MESOCYCLONE_AND_TORNADO_VORTEX)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_climatology_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<ClimatologyMetadataLogicId>(p_logic_id)) {
        case ClimatologyMetadataLogicId::KOPPEN_AND_AIR_MASS_FRONT_PARTITION:
            return detail::make_metadata_task<KoppenAndAirMassFrontPartitionMetadataLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_climatology_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<ClimatologyQueryLogicId>(p_logic_id)) {
        case ClimatologyQueryLogicId::SEVERE_WEATHER_AND_VORTEX_HAZARD:
            return detail::make_query_task<SevereWeatherAndVortexHazardQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_climatology_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<ClimatologyTransformLogicId>(p_logic_id)) {
        case ClimatologyTransformLogicId::SOLAR_RADIATIVE_AND_SYNOPTIC_PRESSURE:
            return detail::make_transform_task<SolarRadiativeAndSynopticPressureTransformLogic<>>();
        case ClimatologyTransformLogicId::GEOSTROPHIC_AND_OROGRAPHIC_WIND:
            return detail::make_transform_task<GeostrophicAndOrographicWindTransformLogic<>>();
        case ClimatologyTransformLogicId::CLAUSIUS_CLAPEYRON_AND_FOEHN_MICROPHYSICS:
            return detail::make_transform_task<ClausiusClapeyronAndFoehnMicrophysicsTransformLogic<>>();
        case ClimatologyTransformLogicId::SUPERCELL_MESOCYCLONE_AND_TORNADO_VORTEX:
            return detail::make_transform_task<SupercellMesocycloneAndTornadoVortexTransformLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_climatology_task_domain() {
    detail::register_spatial_task_domain(
        CLIMATOLOGY_TASK_DOMAIN_NAME,
        "Climatology",
        CLIMATOLOGY_TASK_MANIFEST_PATH,
        CLIMATOLOGY_TASK_MANIFEST_VERSION,
        &generate_climatology_query_ui,
        &generate_climatology_transform_ui,
        &generate_climatology_metadata_ui,
        &create_climatology_transform_task,
        &create_climatology_query_task,
        &create_climatology_metadata_task
    );
}

void unregister_climatology_task_domain() {
    detail::unregister_spatial_task_domain(CLIMATOLOGY_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
