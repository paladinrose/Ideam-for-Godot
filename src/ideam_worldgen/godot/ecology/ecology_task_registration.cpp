#include "godot/ecology/ecology_task_registration.h"

#include "core/ecology/metadata_logic/holdridge_life_zone_and_seral_partition_metadata_logic.h"
#include "core/ecology/query_logic/ecological_harvest_and_wildfire_hazard_query_logic.h"
#include "core/ecology/transform_logic/biogeochemical_nutrient_and_succession_transform_logic.h"
#include "core/ecology/transform_logic/lotka_volterra_trophic_web_transform_logic.h"
#include "core/ecology/transform_logic/rothermel_wildfire_and_disturbance_transform_logic.h"
#include "core/ecology/transform_logic/whittaker_niche_and_canopy_productivity_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_ecology_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<HoldridgeLifeZoneAndSeralPartitionMetadataLogic<>>(
        r_out, static_cast<uint32_t>(EcologyMetadataLogicId::HOLDRIDGE_LIFE_ZONE_AND_SERAL_PARTITION)
    );
}

void generate_ecology_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<EcologicalHarvestAndWildfireHazardQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(EcologyQueryLogicId::ECOLOGICAL_HARVEST_AND_WILDFIRE_HAZARD)
    );
}

void generate_ecology_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<WhittakerNicheAndCanopyProductivityTransformLogic<>>(
        r_out, static_cast<uint32_t>(EcologyTransformLogicId::WHITTAKER_NICHE_AND_CANOPY_PRODUCTIVITY)
    );
    detail::populate_logic_ui_entry<BiogeochemicalNutrientAndSuccessionTransformLogic<>>(
        r_out, static_cast<uint32_t>(EcologyTransformLogicId::BIOGEOCHEMICAL_NUTRIENT_AND_SUCCESSION)
    );
    detail::populate_logic_ui_entry<RothermelWildfireAndDisturbanceTransformLogic<>>(
        r_out, static_cast<uint32_t>(EcologyTransformLogicId::ROTHERMEL_WILDFIRE_AND_DISTURBANCE)
    );
    detail::populate_logic_ui_entry<LotkaVolterraTrophicWebTransformLogic<>>(
        r_out, static_cast<uint32_t>(EcologyTransformLogicId::LOTKA_VOLTERRA_TROPHIC_WEB)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_ecology_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<EcologyMetadataLogicId>(p_logic_id)) {
        case EcologyMetadataLogicId::HOLDRIDGE_LIFE_ZONE_AND_SERAL_PARTITION:
            return detail::make_metadata_task<HoldridgeLifeZoneAndSeralPartitionMetadataLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_ecology_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<EcologyQueryLogicId>(p_logic_id)) {
        case EcologyQueryLogicId::ECOLOGICAL_HARVEST_AND_WILDFIRE_HAZARD:
            return detail::make_query_task<EcologicalHarvestAndWildfireHazardQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_ecology_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<EcologyTransformLogicId>(p_logic_id)) {
        case EcologyTransformLogicId::WHITTAKER_NICHE_AND_CANOPY_PRODUCTIVITY:
            return detail::make_transform_task<WhittakerNicheAndCanopyProductivityTransformLogic<>>();
        case EcologyTransformLogicId::BIOGEOCHEMICAL_NUTRIENT_AND_SUCCESSION:
            return detail::make_transform_task<BiogeochemicalNutrientAndSuccessionTransformLogic<>>();
        case EcologyTransformLogicId::ROTHERMEL_WILDFIRE_AND_DISTURBANCE:
            return detail::make_transform_task<RothermelWildfireAndDisturbanceTransformLogic<>>();
        case EcologyTransformLogicId::LOTKA_VOLTERRA_TROPHIC_WEB:
            return detail::make_transform_task<LotkaVolterraTrophicWebTransformLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_ecology_task_domain() {
    detail::register_spatial_task_domain(
        ECOLOGY_TASK_DOMAIN_NAME,
        "Ecology",
        ECOLOGY_TASK_MANIFEST_PATH,
        ECOLOGY_TASK_MANIFEST_VERSION,
        &generate_ecology_query_ui,
        &generate_ecology_transform_ui,
        &generate_ecology_metadata_ui,
        &create_ecology_transform_task,
        &create_ecology_query_task,
        &create_ecology_metadata_task
    );
}

void unregister_ecology_task_domain() {
    detail::unregister_spatial_task_domain(ECOLOGY_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
