#include "godot/primitives/primitives_task_registration.h"

#include "core/tasks/metadata_logic/render_tier_classifier_metadata_logic.h"
#include "core/tasks/metadata_logic/spatial_stratification_metadata_logic.h"
#include "core/tasks/metadata_task.h"
#include "core/tasks/query_logic/spatial_zone_interference_query_logic.h"
#include "core/tasks/query_task.h"
#include "core/tasks/registration/ideam_task_registry.h"
#include "core/tasks/transform_logic/budget_quota_sampler_transform_logic.h"
#include "core/tasks/transform_logic/palette_clamp_transform_logic.h"
#include "core/tasks/transform_logic/perturbation_transform_logic.h"
#include "core/tasks/transform_task.h"

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>
#include <memory>

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

constexpr const char *kPrimitivesTaskDomain = "Primitives";

enum class PrimitiveTransformLogicId : uint32_t {
    PERTURBATION         = 1u,
    BUDGET_QUOTA_SAMPLER = 2u,
    PALETTE_CLAMP        = 3u
};

enum class PrimitiveQueryLogicId : uint32_t {
    SPATIAL_ZONE_INTERFERENCE = 1u
};

enum class PrimitiveMetadataLogicId : uint32_t {
    SPATIAL_STRATIFICATION = 1u,
    RENDER_TIER_CLASSIFIER = 2u
};

template <typename T_Logic>
void _populate_ui_entry(godot::Dictionary &r_out, uint32_t p_logic_id) {
    godot::Dictionary entry;
    entry["name"] = godot::String::utf8(T_Logic::display_name.data(), static_cast<int>(T_Logic::display_name.size()));
    entry["category"] = godot::String::utf8(T_Logic::ui_category.data(), static_cast<int>(T_Logic::ui_category.size()));
    entry["logic_id"] = static_cast<int64_t>(p_logic_id);
    entry["properties"] = T_Logic::get_ui_properties();
    godot::PackedInt64Array strats;
    strats.push_back(static_cast<int64_t>(MemoryStrategy::FlatStrategy));
    entry["strategies"] = strats;
    r_out[static_cast<int64_t>(p_logic_id)] = entry;
}

void _generate_query_ui(godot::Dictionary &r_out) {
    _populate_ui_entry<SpatialZoneInterferenceQueryLogic<>>(
            r_out, static_cast<uint32_t>(PrimitiveQueryLogicId::SPATIAL_ZONE_INTERFERENCE));
}

void _generate_transform_ui(godot::Dictionary &r_out) {
    _populate_ui_entry<PerturbationTransformLogic<>>(
            r_out, static_cast<uint32_t>(PrimitiveTransformLogicId::PERTURBATION));
    _populate_ui_entry<BudgetQuotaSamplerTransformLogic<>>(
            r_out, static_cast<uint32_t>(PrimitiveTransformLogicId::BUDGET_QUOTA_SAMPLER));
    _populate_ui_entry<PaletteClampTransformLogic<>>(
            r_out, static_cast<uint32_t>(PrimitiveTransformLogicId::PALETTE_CLAMP));
}

void _generate_metadata_ui(godot::Dictionary &r_out) {
    _populate_ui_entry<SpatialStratificationMetadataLogic<>>(
            r_out, static_cast<uint32_t>(PrimitiveMetadataLogicId::SPATIAL_STRATIFICATION));
    _populate_ui_entry<RenderTierClassifierMetadataLogic<>>(
            r_out, static_cast<uint32_t>(PrimitiveMetadataLogicId::RENDER_TIER_CLASSIFIER));
}

std::unique_ptr<INativeTask> _create_transform(uint32_t p_logic_id, uint32_t, uint32_t, uint32_t) {
    switch (static_cast<PrimitiveTransformLogicId>(p_logic_id)) {
        case PrimitiveTransformLogicId::PERTURBATION:
            return std::make_unique<TransformTask<PerturbationTransformLogic<>>>();
        case PrimitiveTransformLogicId::BUDGET_QUOTA_SAMPLER:
            return std::make_unique<TransformTask<BudgetQuotaSamplerTransformLogic<>>>();
        case PrimitiveTransformLogicId::PALETTE_CLAMP:
            return std::make_unique<TransformTask<PaletteClampTransformLogic<>>>();
        default:
            return nullptr;
    }
}

std::unique_ptr<INativeTask> _create_query(uint32_t p_op_id, uint32_t p_logic_id, uint32_t, uint32_t, uint32_t) {
    if (static_cast<PrimitiveQueryLogicId>(p_logic_id) != PrimitiveQueryLogicId::SPATIAL_ZONE_INTERFERENCE) {
        return nullptr;
    }
    if (static_cast<QueryOp>(p_op_id) == QueryOp::ADD) {
        return std::make_unique<QueryTask<SpatialZoneInterferenceQueryLogic<>, QueryOp::ADD>>();
    }
    return std::make_unique<QueryTask<SpatialZoneInterferenceQueryLogic<>, QueryOp::CULL>>();
}

std::unique_ptr<INativeTask> _create_metadata(uint32_t p_logic_id, uint32_t, uint32_t, uint32_t) {
    if (static_cast<PrimitiveMetadataLogicId>(p_logic_id) == PrimitiveMetadataLogicId::SPATIAL_STRATIFICATION) {
        return std::make_unique<MetadataTask<SpatialStratificationMetadataLogic<>>>();
    }
    if (static_cast<PrimitiveMetadataLogicId>(p_logic_id) == PrimitiveMetadataLogicId::RENDER_TIER_CLASSIFIER) {
        return std::make_unique<MetadataTask<RenderTierClassifierMetadataLogic<>>>();
    }
    return nullptr;
}

} // namespace

void register_primitives_task_domain() {
    IdeamTaskRegistry *reg = IdeamTaskRegistry::get_singleton();
    if (!reg) return;

    TaskDomainPack pack;
    pack.domain_name = godot::StringName(kPrimitivesTaskDomain);
    pack.ui_menu_prefix = "Primitives";
    pack.manifest_path = "res://addons/ideam/resources/primitives_task_manifest.tres";
    pack.expected_manifest_version = 1;
    pack.is_core = false; // Do not overwrite "Core" active_manifest_.
    pack.is_active_in_editor = true;
    pack.generate_query_ui = &_generate_query_ui;
    pack.generate_transform_ui = &_generate_transform_ui;
    pack.generate_metadata_ui = &_generate_metadata_ui;
    pack.create_transform = &_create_transform;
    pack.create_query = &_create_query;
    pack.create_metadata = &_create_metadata;

    godot::Ref<TaskManifest> in_memory_manifest;
    in_memory_manifest.instantiate();
    in_memory_manifest->set_plugin_domain(pack.domain_name);
    in_memory_manifest->set_manifest_version(pack.expected_manifest_version);
    godot::Dictionary qm, tm, mm;
    _generate_query_ui(qm);
    _generate_transform_ui(tm);
    _generate_metadata_ui(mm);
    in_memory_manifest->set_query_matrix(qm);
    in_memory_manifest->set_transform_matrix(tm);
    in_memory_manifest->set_metadata_matrix(mm);
    pack.manifest = in_memory_manifest;

    reg->register_domain_pack(pack);
}

void unregister_primitives_task_domain() {
    // IdeamTaskRegistry is cleaned up centrally by unregister_tasks_types().
}

} // namespace ideam::godot_ext
