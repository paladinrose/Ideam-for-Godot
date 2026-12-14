#include "godot/networking/networking_task_registration.h"

#include "core/networking/metadata_logic/network_interest_partition_metadata_logic.h"
#include "core/networking/query_logic/network_desync_verify_query_logic.h"
#include "core/networking/query_logic/network_dirty_entity_query_logic.h"
#include "core/networking/transform_logic/network_delta_pack_transform_logic.h"
#include "core/networking/transform_logic/network_delta_unpack_transform_logic.h"
#include "core/networking/transform_logic/network_dirty_bitset_diff_transform_logic.h"
#include "core/networking/transform_logic/network_rollback_snapshot_transform_logic.h"
#include "core/networking/transform_logic/network_state_interpolate_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_networking_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<NetworkDirtyEntityQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(NetworkingQueryLogicId::DIRTY_ENTITY)
    );
    detail::populate_logic_ui_entry<NetworkDesyncVerifyQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(NetworkingQueryLogicId::DESYNC_VERIFY)
    );
}

void generate_networking_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<NetworkDirtyBitsetDiffTransformLogic<>>(
        r_out, static_cast<uint32_t>(NetworkingTransformLogicId::DIRTY_BITSET_DIFF)
    );
    detail::populate_logic_ui_entry<NetworkDeltaPackTransformLogic<>>(
        r_out, static_cast<uint32_t>(NetworkingTransformLogicId::DELTA_PACK)
    );
    detail::populate_logic_ui_entry<NetworkDeltaUnpackTransformLogic<>>(
        r_out, static_cast<uint32_t>(NetworkingTransformLogicId::DELTA_UNPACK)
    );
    detail::populate_logic_ui_entry<NetworkRollbackSnapshotTransformLogic<>>(
        r_out, static_cast<uint32_t>(NetworkingTransformLogicId::ROLLBACK_SNAPSHOT)
    );
    detail::populate_logic_ui_entry<NetworkStateInterpolateTransformLogic<>>(
        r_out, static_cast<uint32_t>(NetworkingTransformLogicId::STATE_INTERPOLATE)
    );
}

void generate_networking_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<NetworkInterestPartitionMetadataLogic<>>(
        r_out, static_cast<uint32_t>(NetworkingMetadataLogicId::INTEREST_PARTITION)
    );
}

template <template <typename, typename, template <typename, typename> class> class LogicT>
[[nodiscard]] std::unique_ptr<INativeTask> make_numeric_or_vector_transform(MemoryTypes p_type) {
    switch (p_type) {
        case MemoryTypes::FLOAT32:  return detail::make_transform_task<LogicT<float, FlatStrategy, SingleElementView>>();
        case MemoryTypes::FLOAT64:  return detail::make_transform_task<LogicT<double, FlatStrategy, SingleElementView>>();
        case MemoryTypes::INT32:    return detail::make_transform_task<LogicT<int32_t, FlatStrategy, SingleElementView>>();
        case MemoryTypes::INT64:    return detail::make_transform_task<LogicT<int64_t, FlatStrategy, SingleElementView>>();
        case MemoryTypes::VECTOR2:  return detail::make_transform_task<LogicT<godot::Vector2, FlatStrategy, SingleElementView>>();
        case MemoryTypes::VECTOR4:  return detail::make_transform_task<LogicT<godot::Vector4, FlatStrategy, SingleElementView>>();
        case MemoryTypes::VECTOR3:
        default:                    return detail::make_transform_task<LogicT<godot::Vector3, FlatStrategy, SingleElementView>>();
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_networking_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<NetworkingTransformLogicId>(p_logic_id)) {
        case NetworkingTransformLogicId::DIRTY_BITSET_DIFF:
            return make_numeric_or_vector_transform<NetworkDirtyBitsetDiffTransformLogic>(type_id);
        case NetworkingTransformLogicId::DELTA_PACK:
            return make_numeric_or_vector_transform<NetworkDeltaPackTransformLogic>(type_id);
        case NetworkingTransformLogicId::DELTA_UNPACK:
            return make_numeric_or_vector_transform<NetworkDeltaUnpackTransformLogic>(type_id);
        case NetworkingTransformLogicId::ROLLBACK_SNAPSHOT:
            return make_numeric_or_vector_transform<NetworkRollbackSnapshotTransformLogic>(type_id);
        case NetworkingTransformLogicId::STATE_INTERPOLATE:
            switch (type_id) {
                case MemoryTypes::FLOAT32: return detail::make_transform_task<NetworkStateInterpolateTransformLogic<float>>();
                case MemoryTypes::FLOAT64: return detail::make_transform_task<NetworkStateInterpolateTransformLogic<double>>();
                case MemoryTypes::VECTOR2: return detail::make_transform_task<NetworkStateInterpolateTransformLogic<godot::Vector2>>();
                case MemoryTypes::VECTOR4: return detail::make_transform_task<NetworkStateInterpolateTransformLogic<godot::Vector4>>();
                case MemoryTypes::VECTOR3:
                default:                   return detail::make_transform_task<NetworkStateInterpolateTransformLogic<godot::Vector3>>();
            }
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_networking_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<NetworkingQueryLogicId>(p_logic_id)) {
        case NetworkingQueryLogicId::DIRTY_ENTITY:
            if (type_id == MemoryTypes::INT64) {
                return detail::make_query_task<NetworkDirtyEntityQueryLogic<int64_t>>(p_op_id);
            }
            if (type_id == MemoryTypes::INT32) {
                return detail::make_query_task<NetworkDirtyEntityQueryLogic<int32_t>>(p_op_id);
            }
            return detail::make_query_task<NetworkDirtyEntityQueryLogic<uint32_t>>(p_op_id);
        case NetworkingQueryLogicId::DESYNC_VERIFY:
            if (type_id == MemoryTypes::INT64) {
                return detail::make_query_task<NetworkDesyncVerifyQueryLogic<int64_t>>(p_op_id);
            }
            if (type_id == MemoryTypes::INT32) {
                return detail::make_query_task<NetworkDesyncVerifyQueryLogic<int32_t>>(p_op_id);
            }
            return detail::make_query_task<NetworkDesyncVerifyQueryLogic<uint32_t>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_networking_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<NetworkingMetadataLogicId>(p_logic_id)) {
        case NetworkingMetadataLogicId::INTEREST_PARTITION:
            if (type_id == MemoryTypes::VECTOR2) {
                return detail::make_metadata_task<NetworkInterestPartitionMetadataLogic<godot::Vector2>>();
            }
            return detail::make_metadata_task<NetworkInterestPartitionMetadataLogic<godot::Vector3>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_networking_task_domain() {
    detail::register_spatial_task_domain(
        NETWORKING_TASK_DOMAIN_NAME,
        "Networking",
        NETWORKING_TASK_MANIFEST_PATH,
        NETWORKING_TASK_MANIFEST_VERSION,
        &generate_networking_query_ui,
        &generate_networking_transform_ui,
        &generate_networking_metadata_ui,
        &create_networking_transform_task,
        &create_networking_query_task,
        &create_networking_metadata_task
    );
}

void unregister_networking_task_domain() {
    detail::unregister_spatial_task_domain(NETWORKING_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
