#include "godot/geomorphology/geomorphology_task_registration.h"

#include "core/geomorphology/metadata_logic/drainage_basin_and_strahler_partition_metadata_logic.h"
#include "core/geomorphology/query_logic/geomorphic_hazard_and_resource_vein_query_logic.h"
#include "core/geomorphology/transform_logic/groundwater_karst_and_pedogenesis_transform_logic.h"
#include "core/geomorphology/transform_logic/shallow_water_pipe_hydrology_transform_logic.h"
#include "core/geomorphology/transform_logic/stream_power_and_talus_erosion_transform_logic.h"
#include "core/geomorphology/transform_logic/tectonic_uplift_and_orogeny_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_geomorphology_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<DrainageBasinAndStrahlerPartitionMetadataLogic<>>(
        r_out, static_cast<uint32_t>(GeomorphologyMetadataLogicId::DRAINAGE_BASIN_AND_STRAHLER_PARTITION)
    );
}

void generate_geomorphology_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<GeomorphicHazardAndResourceVeinQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(GeomorphologyQueryLogicId::GEOMORPHIC_HAZARD_AND_RESOURCE_VEIN)
    );
}

void generate_geomorphology_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<TectonicUpliftAndOrogenyTransformLogic<>>(
        r_out, static_cast<uint32_t>(GeomorphologyTransformLogicId::TECTONIC_UPLIFT_AND_OROGENY)
    );
    detail::populate_logic_ui_entry<ShallowWaterPipeHydrologyTransformLogic<>>(
        r_out, static_cast<uint32_t>(GeomorphologyTransformLogicId::SHALLOW_WATER_PIPE_HYDROLOGY)
    );
    detail::populate_logic_ui_entry<StreamPowerAndTalusErosionTransformLogic<>>(
        r_out, static_cast<uint32_t>(GeomorphologyTransformLogicId::STREAM_POWER_AND_TALUS_EROSION)
    );
    detail::populate_logic_ui_entry<GroundwaterKarstAndPedogenesisTransformLogic<>>(
        r_out, static_cast<uint32_t>(GeomorphologyTransformLogicId::GROUNDWATER_KARST_AND_PEDOGENESIS)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_geomorphology_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<GeomorphologyMetadataLogicId>(p_logic_id)) {
        case GeomorphologyMetadataLogicId::DRAINAGE_BASIN_AND_STRAHLER_PARTITION:
            return detail::make_metadata_task<DrainageBasinAndStrahlerPartitionMetadataLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_geomorphology_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<GeomorphologyQueryLogicId>(p_logic_id)) {
        case GeomorphologyQueryLogicId::GEOMORPHIC_HAZARD_AND_RESOURCE_VEIN:
            return detail::make_query_task<GeomorphicHazardAndResourceVeinQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_geomorphology_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<GeomorphologyTransformLogicId>(p_logic_id)) {
        case GeomorphologyTransformLogicId::TECTONIC_UPLIFT_AND_OROGENY:
            return detail::make_transform_task<TectonicUpliftAndOrogenyTransformLogic<>>();
        case GeomorphologyTransformLogicId::SHALLOW_WATER_PIPE_HYDROLOGY:
            return detail::make_transform_task<ShallowWaterPipeHydrologyTransformLogic<>>();
        case GeomorphologyTransformLogicId::STREAM_POWER_AND_TALUS_EROSION:
            return detail::make_transform_task<StreamPowerAndTalusErosionTransformLogic<>>();
        case GeomorphologyTransformLogicId::GROUNDWATER_KARST_AND_PEDOGENESIS:
            return detail::make_transform_task<GroundwaterKarstAndPedogenesisTransformLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_geomorphology_task_domain() {
    detail::register_spatial_task_domain(
        GEOMORPHOLOGY_TASK_DOMAIN_NAME,
        "Geomorphology",
        GEOMORPHOLOGY_TASK_MANIFEST_PATH,
        GEOMORPHOLOGY_TASK_MANIFEST_VERSION,
        &generate_geomorphology_query_ui,
        &generate_geomorphology_transform_ui,
        &generate_geomorphology_metadata_ui,
        &create_geomorphology_transform_task,
        &create_geomorphology_query_task,
        &create_geomorphology_metadata_task
    );
}

void unregister_geomorphology_task_domain() {
    detail::unregister_spatial_task_domain(GEOMORPHOLOGY_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
