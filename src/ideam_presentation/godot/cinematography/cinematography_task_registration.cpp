#include "godot/cinematography/cinematography_task_registration.h"

#include "core/cinematography/metadata_logic/camera_depth_band_partition_metadata_logic.h"
#include "core/cinematography/query_logic/directional_query_logic.h"
#include "core/cinematography/query_logic/frustum_query_logic.h"
#include "core/cinematography/transform_logic/camera_rig_blend_transform_logic.h"
#include "core/cinematography/transform_logic/shadow_transform_batch_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_cinematography_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<FrustumQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(CinematographyQueryLogicId::FRUSTUM_QUERY)
    );
    detail::populate_logic_ui_entry<DirectionalQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(CinematographyQueryLogicId::DIRECTIONAL_QUERY)
    );
}

void generate_cinematography_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ShadowTransformBatchTransformLogic<>>(
        r_out, static_cast<uint32_t>(CinematographyTransformLogicId::SHADOW_TRANSFORM_BATCH)
    );
    detail::populate_logic_ui_entry<CameraRigBlendTransformLogic<>>(
        r_out, static_cast<uint32_t>(CinematographyTransformLogicId::CAMERA_RIG_BLEND)
    );
}

void generate_cinematography_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<CameraDepthBandPartitionMetadataLogic<>>(
        r_out, static_cast<uint32_t>(CinematographyMetadataLogicId::CAMERA_DEPTH_BAND_PARTITION)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_cinematography_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<CinematographyTransformLogicId>(p_logic_id)) {
        case CinematographyTransformLogicId::SHADOW_TRANSFORM_BATCH:
            switch (type_id) {
                case MemoryTypes::BYTE:    return detail::make_transform_task<ShadowTransformBatchTransformLogic<uint8_t>>();
                case MemoryTypes::VECTOR4: return detail::make_transform_task<ShadowTransformBatchTransformLogic<godot::Vector4>>();
                case MemoryTypes::VECTOR3:
                default:                   return detail::make_transform_task<ShadowTransformBatchTransformLogic<godot::Vector3>>();
            }
        case CinematographyTransformLogicId::CAMERA_RIG_BLEND:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<CameraRigBlendTransformLogic<float>>();
            }
            return detail::make_transform_task<CameraRigBlendTransformLogic<uint8_t>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_cinematography_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<CinematographyQueryLogicId>(p_logic_id)) {
        case CinematographyQueryLogicId::FRUSTUM_QUERY:
            if (type_id == MemoryTypes::VECTOR4) {
                return detail::make_query_task<FrustumQueryLogic<godot::Vector4>>(p_op_id);
            }
            return detail::make_query_task<FrustumQueryLogic<godot::Vector3>>(p_op_id);
        case CinematographyQueryLogicId::DIRECTIONAL_QUERY:
            switch (type_id) {
                case MemoryTypes::VECTOR2: return detail::make_query_task<DirectionalQueryLogic<godot::Vector2>>(p_op_id);
                case MemoryTypes::VECTOR4: return detail::make_query_task<DirectionalQueryLogic<godot::Vector4>>(p_op_id);
                case MemoryTypes::VECTOR3:
                default:                   return detail::make_query_task<DirectionalQueryLogic<godot::Vector3>>(p_op_id);
            }
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_cinematography_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<CinematographyMetadataLogicId>(p_logic_id)) {
        case CinematographyMetadataLogicId::CAMERA_DEPTH_BAND_PARTITION:
            if (type_id == MemoryTypes::VECTOR4) {
                return detail::make_metadata_task<CameraDepthBandPartitionMetadataLogic<godot::Vector4>>();
            }
            return detail::make_metadata_task<CameraDepthBandPartitionMetadataLogic<godot::Vector3>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_cinematography_task_domain() {
    detail::register_spatial_task_domain(
        CINEMATOGRAPHY_TASK_DOMAIN_NAME,
        "Cinematography",
        CINEMATOGRAPHY_TASK_MANIFEST_PATH,
        CINEMATOGRAPHY_TASK_MANIFEST_VERSION,
        &generate_cinematography_query_ui,
        &generate_cinematography_transform_ui,
        &generate_cinematography_metadata_ui,
        &create_cinematography_transform_task,
        &create_cinematography_query_task,
        &create_cinematography_metadata_task
    );
}

void unregister_cinematography_task_domain() {
    detail::unregister_spatial_task_domain(CINEMATOGRAPHY_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
