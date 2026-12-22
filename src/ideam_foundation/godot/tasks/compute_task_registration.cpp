#include "godot/tasks/compute_task_registration.h"

#include "core/compute/rd_compute_pipeline_dispatch_transform_logic.h"
#include "core/compute/rd_push_constant_pack_transform_logic.h"
#include "core/compute/rd_std140_std430_layout_pack_transform_logic.h"
#include "core/compute/rd_storage_buffer_sync_transform_logic.h"
#include "core/compute/rd_texture_2drd_bridge_transform_logic.h"
#include "core/tasks/registration/ideam_task_registry.h"
#include "core/tasks/transform_task.h"

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>
#include <memory>

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

constexpr const char *kComputeTaskDomain = "Compute";

enum class ComputeTransformLogicId : uint32_t {
    RD_STORAGE_BUFFER_SYNC       = 1u,
    RD_TEXTURE_2DRD_BRIDGE       = 2u,
    RD_STD140_STD430_LAYOUT_PACK = 3u,
    RD_PUSH_CONSTANT_PACK        = 4u,
    RD_COMPUTE_PIPELINE_DISPATCH = 5u
};

template <typename T_Logic>
void _populate_ui_entry(godot::Dictionary &r_out, uint32_t p_logic_id, MemoryStrategy p_default_strategy) {
    godot::Dictionary entry;
    entry["name"] = godot::String::utf8(T_Logic::display_name.data(), static_cast<int>(T_Logic::display_name.size()));
    entry["category"] = godot::String::utf8(T_Logic::ui_category.data(), static_cast<int>(T_Logic::ui_category.size()));
    entry["logic_id"] = static_cast<int64_t>(p_logic_id);
    entry["properties"] = T_Logic::get_ui_properties();
    godot::PackedInt64Array strats;
    strats.push_back(static_cast<int64_t>(p_default_strategy));
    entry["strategies"] = strats;
    r_out[static_cast<int64_t>(p_logic_id)] = entry;
}

void _generate_transform_ui(godot::Dictionary &r_out) {
    _populate_ui_entry<RDStorageBufferSyncTransformLogic<>>(
            r_out,
            static_cast<uint32_t>(ComputeTransformLogicId::RD_STORAGE_BUFFER_SYNC),
            MemoryStrategy::FlatStrategy);
    _populate_ui_entry<RDTexture2DRDBridgeTransformLogic<>>(
            r_out,
            static_cast<uint32_t>(ComputeTransformLogicId::RD_TEXTURE_2DRD_BRIDGE),
            MemoryStrategy::Spatial2DStrategy);
    _populate_ui_entry<RDStd140Std430LayoutPackTransformLogic<>>(
            r_out,
            static_cast<uint32_t>(ComputeTransformLogicId::RD_STD140_STD430_LAYOUT_PACK),
            MemoryStrategy::SoAStrategy);
    _populate_ui_entry<RDPushConstantPackTransformLogic<>>(
            r_out,
            static_cast<uint32_t>(ComputeTransformLogicId::RD_PUSH_CONSTANT_PACK),
            MemoryStrategy::FlatStrategy);
    _populate_ui_entry<RDComputePipelineDispatchTransformLogic<>>(
            r_out,
            static_cast<uint32_t>(ComputeTransformLogicId::RD_COMPUTE_PIPELINE_DISPATCH),
            MemoryStrategy::FlatStrategy);
}

std::unique_ptr<INativeTask> _create_transform(uint32_t p_logic_id, uint32_t, uint32_t, uint32_t) {
    switch (static_cast<ComputeTransformLogicId>(p_logic_id)) {
        case ComputeTransformLogicId::RD_STORAGE_BUFFER_SYNC:
            return std::make_unique<TransformTask<RDStorageBufferSyncTransformLogic<>>>();
        case ComputeTransformLogicId::RD_TEXTURE_2DRD_BRIDGE:
            return std::make_unique<TransformTask<RDTexture2DRDBridgeTransformLogic<>>>();
        case ComputeTransformLogicId::RD_STD140_STD430_LAYOUT_PACK:
            return std::make_unique<TransformTask<RDStd140Std430LayoutPackTransformLogic<>>>();
        case ComputeTransformLogicId::RD_PUSH_CONSTANT_PACK:
            return std::make_unique<TransformTask<RDPushConstantPackTransformLogic<>>>();
        case ComputeTransformLogicId::RD_COMPUTE_PIPELINE_DISPATCH:
            return std::make_unique<TransformTask<RDComputePipelineDispatchTransformLogic<>>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_compute_task_domain() {
    IdeamTaskRegistry *reg = IdeamTaskRegistry::get_singleton();
    if (!reg) {
        return;
    }

    TaskDomainPack pack;
    pack.domain_name = godot::StringName(kComputeTaskDomain);
    pack.ui_menu_prefix = "Compute";
    pack.manifest_path = "res://addons/ideam/resources/compute_task_manifest.tres";
    pack.expected_manifest_version = 1;
    pack.is_core = false; // Do not overwrite "Core" active_manifest_.
    pack.is_active_in_editor = true;
    pack.generate_transform_ui = &_generate_transform_ui;
    pack.create_transform = &_create_transform;

    godot::Ref<TaskManifest> in_memory_manifest;
    in_memory_manifest.instantiate();
    in_memory_manifest->set_plugin_domain(pack.domain_name);
    in_memory_manifest->set_manifest_version(pack.expected_manifest_version);
    godot::Dictionary tm;
    _generate_transform_ui(tm);
    in_memory_manifest->set_transform_matrix(tm);
    pack.manifest = in_memory_manifest;

    reg->register_domain_pack(pack);
}

void unregister_compute_task_domain() {
    // IdeamTaskRegistry is cleaned up centrally by unregister_tasks_types().
}

} // namespace ideam::godot_ext
