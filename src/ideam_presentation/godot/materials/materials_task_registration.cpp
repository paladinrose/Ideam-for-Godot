#include "godot/materials/materials_task_registration.h"

#include "core/materials/metadata_logic/material_variant_bucket_metadata_logic.h"
#include "core/materials/query_logic/shader_parameter_epsilon_dirty_query_logic.h"
#include "core/materials/transform_logic/global_shader_parameter_sync_transform_logic.h"
#include "core/materials/transform_logic/instance_shader_param_batch_transform_logic.h"
#include "core/materials/transform_logic/shader_data_texture_pack_transform_logic.h"
#include "core/materials/transform_logic/shader_material_param_sync_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_materials_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ShaderParameterEpsilonDirtyQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(MaterialsQueryLogicId::SHADER_PARAM_EPSILON_DIRTY)
    );
}

void generate_materials_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<GlobalShaderParameterSyncTransformLogic<>>(
        r_out, static_cast<uint32_t>(MaterialsTransformLogicId::GLOBAL_SHADER_PARAM_SYNC)
    );
    detail::populate_logic_ui_entry<InstanceShaderParamBatchTransformLogic<>>(
        r_out, static_cast<uint32_t>(MaterialsTransformLogicId::INSTANCE_SHADER_PARAM_SYNC)
    );
    detail::populate_logic_ui_entry<ShaderMaterialParamSyncTransformLogic<>>(
        r_out, static_cast<uint32_t>(MaterialsTransformLogicId::SHADER_MATERIAL_PARAM_SYNC)
    );
    detail::populate_logic_ui_entry<ShaderDataTexturePackTransformLogic<>>(
        r_out, static_cast<uint32_t>(MaterialsTransformLogicId::SHADER_DATA_TEXTURE_PACK)
    );
}

void generate_materials_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<MaterialVariantBucketMetadataLogic<>>(
        r_out, static_cast<uint32_t>(MaterialsMetadataLogicId::MATERIAL_VARIANT_BUCKET)
    );
}

template <template <typename> class LogicT>
[[nodiscard]] std::unique_ptr<INativeTask> make_shader_uniform_transform(MemoryTypes p_type) {
    switch (p_type) {
        case MemoryTypes::INT32:   return detail::make_transform_task<LogicT<int32_t>>();
        case MemoryTypes::VECTOR2: return detail::make_transform_task<LogicT<godot::Vector2>>();
        case MemoryTypes::VECTOR3: return detail::make_transform_task<LogicT<godot::Vector3>>();
        case MemoryTypes::VECTOR4: return detail::make_transform_task<LogicT<godot::Vector4>>();
        case MemoryTypes::COLOR:   return detail::make_transform_task<LogicT<godot::Color>>();
        case MemoryTypes::FLOAT32:
        default:                   return detail::make_transform_task<LogicT<float>>();
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_materials_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<MaterialsTransformLogicId>(p_logic_id)) {
        case MaterialsTransformLogicId::GLOBAL_SHADER_PARAM_SYNC:
            return make_shader_uniform_transform<GlobalShaderParameterSyncTransformLogic>(type_id);
        case MaterialsTransformLogicId::INSTANCE_SHADER_PARAM_SYNC:
            return make_shader_uniform_transform<InstanceShaderParamBatchTransformLogic>(type_id);
        case MaterialsTransformLogicId::SHADER_MATERIAL_PARAM_SYNC:
            return make_shader_uniform_transform<ShaderMaterialParamSyncTransformLogic>(type_id);
        case MaterialsTransformLogicId::SHADER_DATA_TEXTURE_PACK:
            switch (type_id) {
                case MemoryTypes::FLOAT32: return detail::make_transform_task<ShaderDataTexturePackTransformLogic<float>>();
                case MemoryTypes::VECTOR3: return detail::make_transform_task<ShaderDataTexturePackTransformLogic<godot::Vector3>>();
                case MemoryTypes::COLOR:   return detail::make_transform_task<ShaderDataTexturePackTransformLogic<godot::Color>>();
                case MemoryTypes::VECTOR4:
                default:                   return detail::make_transform_task<ShaderDataTexturePackTransformLogic<godot::Vector4>>();
            }
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_materials_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<MaterialsQueryLogicId>(p_logic_id)) {
        case MaterialsQueryLogicId::SHADER_PARAM_EPSILON_DIRTY:
            switch (type_id) {
                case MemoryTypes::VECTOR2: return detail::make_query_task<ShaderParameterEpsilonDirtyQueryLogic<godot::Vector2>>(p_op_id);
                case MemoryTypes::VECTOR3: return detail::make_query_task<ShaderParameterEpsilonDirtyQueryLogic<godot::Vector3>>(p_op_id);
                case MemoryTypes::VECTOR4: return detail::make_query_task<ShaderParameterEpsilonDirtyQueryLogic<godot::Vector4>>(p_op_id);
                case MemoryTypes::COLOR:   return detail::make_query_task<ShaderParameterEpsilonDirtyQueryLogic<godot::Color>>(p_op_id);
                case MemoryTypes::FLOAT32:
                default:                   return detail::make_query_task<ShaderParameterEpsilonDirtyQueryLogic<float>>(p_op_id);
            }
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_materials_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<MaterialsMetadataLogicId>(p_logic_id)) {
        case MaterialsMetadataLogicId::MATERIAL_VARIANT_BUCKET:
            if (type_id == MemoryTypes::INT64) {
                return detail::make_metadata_task<MaterialVariantBucketMetadataLogic<int64_t>>();
            }
            if (type_id == MemoryTypes::INT32) {
                return detail::make_metadata_task<MaterialVariantBucketMetadataLogic<int32_t>>();
            }
            return detail::make_metadata_task<MaterialVariantBucketMetadataLogic<uint32_t>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_materials_task_domain() {
    detail::register_spatial_task_domain(
        MATERIALS_TASK_DOMAIN_NAME,
        "Materials",
        MATERIALS_TASK_MANIFEST_PATH,
        MATERIALS_TASK_MANIFEST_VERSION,
        &generate_materials_query_ui,
        &generate_materials_transform_ui,
        &generate_materials_metadata_ui,
        &create_materials_transform_task,
        &create_materials_query_task,
        &create_materials_metadata_task
    );
}

void unregister_materials_task_domain() {
    detail::unregister_spatial_task_domain(MATERIALS_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
