#include "godot/networking/data_oriented_networking.h"

#include "core/memory/memory_manager_dod.h"
#include "core/networking/networking_ops.h"
#include "core/tasks/task_graph_dod.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/scene_multiplayer.hpp>
#include <godot_cpp/classes/scene_replication_config.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/quaternion.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstring>
#include <vector>

namespace ideam::godot_ext {

namespace {

int32_t resolve_local_peer_id(const godot::Ref<godot::MultiplayerAPI> &p_api) noexcept {
    if (p_api.is_valid() && p_api->has_multiplayer_peer()) {
        return p_api->get_unique_id();
    }
    return 1;
}

bool write_variant_to_field(
    const core::WireFieldDescPOD &p_f,
    uint8_t *r_dst,
    const godot::Variant &p_val
) noexcept {
    const auto ftype = static_cast<core::WireFieldType>(p_f.field_type);
    switch (ftype) {
        case core::WireFieldType::BOOL:
            *r_dst = static_cast<bool>(p_val) ? 1u : 0u;
            return true;
        case core::WireFieldType::INT32: {
            const int32_t v = static_cast<int32_t>(static_cast<int64_t>(p_val));
            std::memcpy(r_dst, &v, sizeof(v));
            return true;
        }
        case core::WireFieldType::UINT32: {
            const uint32_t v = static_cast<uint32_t>(static_cast<int64_t>(p_val));
            std::memcpy(r_dst, &v, sizeof(v));
            return true;
        }
        case core::WireFieldType::INT64: {
            const int64_t v = static_cast<int64_t>(p_val);
            std::memcpy(r_dst, &v, sizeof(v));
            return true;
        }
        case core::WireFieldType::FLOAT32: {
            const float v = static_cast<float>(static_cast<double>(p_val));
            std::memcpy(r_dst, &v, sizeof(v));
            return true;
        }
        case core::WireFieldType::FLOAT64: {
            const double v = static_cast<double>(p_val);
            std::memcpy(r_dst, &v, sizeof(v));
            return true;
        }
        case core::WireFieldType::VECTOR2: {
            const godot::Vector2 v = static_cast<godot::Vector2>(p_val);
            const float arr[2] = {static_cast<float>(v.x), static_cast<float>(v.y)};
            std::memcpy(r_dst, arr, sizeof(arr));
            return true;
        }
        case core::WireFieldType::VECTOR3: {
            const godot::Vector3 v = static_cast<godot::Vector3>(p_val);
            const float arr[3] = {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)};
            std::memcpy(r_dst, arr, sizeof(arr));
            return true;
        }
        case core::WireFieldType::VECTOR4: {
            const godot::Vector4 v = static_cast<godot::Vector4>(p_val);
            const float arr[4] = {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z), static_cast<float>(v.w)};
            std::memcpy(r_dst, arr, sizeof(arr));
            return true;
        }
        case core::WireFieldType::QUATERNION: {
            const godot::Quaternion q = static_cast<godot::Quaternion>(p_val);
            const float arr[4] = {static_cast<float>(q.x), static_cast<float>(q.y), static_cast<float>(q.z), static_cast<float>(q.w)};
            std::memcpy(r_dst, arr, sizeof(arr));
            return true;
        }
        case core::WireFieldType::COLOR: {
            const godot::Color c = static_cast<godot::Color>(p_val);
            const float arr[4] = {c.r, c.g, c.b, c.a};
            std::memcpy(r_dst, arr, sizeof(arr));
            return true;
        }
        case core::WireFieldType::BYTES_FIXED: {
            const godot::PackedByteArray bytes = p_val;
            const size_t copy_len = std::min<size_t>(p_f.record_byte_size, static_cast<size_t>(bytes.size()));
            std::memset(r_dst, 0, p_f.record_byte_size);
            if (copy_len > 0u) {
                std::memcpy(r_dst, bytes.ptr(), copy_len);
            }
            return true;
        }
        default:
            return false;
    }
}

godot::Variant read_variant_from_field(
    const core::WireFieldDescPOD &p_f,
    const uint8_t *p_src
) {
    const auto ftype = static_cast<core::WireFieldType>(p_f.field_type);
    switch (ftype) {
        case core::WireFieldType::BOOL:
            return (*p_src != 0u);
        case core::WireFieldType::INT32: {
            int32_t v = 0;
            std::memcpy(&v, p_src, sizeof(v));
            return static_cast<int64_t>(v);
        }
        case core::WireFieldType::UINT32: {
            uint32_t v = 0u;
            std::memcpy(&v, p_src, sizeof(v));
            return static_cast<int64_t>(v);
        }
        case core::WireFieldType::INT64: {
            int64_t v = 0;
            std::memcpy(&v, p_src, sizeof(v));
            return v;
        }
        case core::WireFieldType::FLOAT32: {
            float v = 0.0f;
            std::memcpy(&v, p_src, sizeof(v));
            return static_cast<double>(v);
        }
        case core::WireFieldType::FLOAT64: {
            double v = 0.0;
            std::memcpy(&v, p_src, sizeof(v));
            return v;
        }
        case core::WireFieldType::VECTOR2: {
            float arr[2] = {};
            std::memcpy(arr, p_src, sizeof(arr));
            return godot::Vector2(arr[0], arr[1]);
        }
        case core::WireFieldType::VECTOR3: {
            float arr[3] = {};
            std::memcpy(arr, p_src, sizeof(arr));
            return godot::Vector3(arr[0], arr[1], arr[2]);
        }
        case core::WireFieldType::VECTOR4: {
            float arr[4] = {};
            std::memcpy(arr, p_src, sizeof(arr));
            return godot::Vector4(arr[0], arr[1], arr[2], arr[3]);
        }
        case core::WireFieldType::QUATERNION: {
            float arr[4] = {};
            std::memcpy(arr, p_src, sizeof(arr));
            return godot::Quaternion(arr[0], arr[1], arr[2], arr[3]);
        }
        case core::WireFieldType::COLOR: {
            float arr[4] = {};
            std::memcpy(arr, p_src, sizeof(arr));
            return godot::Color(arr[0], arr[1], arr[2], arr[3]);
        }
        case core::WireFieldType::BYTES_FIXED: {
            godot::PackedByteArray out;
            out.resize(static_cast<int64_t>(p_f.record_byte_size));
            std::memcpy(out.ptrw(), p_src, p_f.record_byte_size);
            return out;
        }
        default:
            return godot::Variant();
    }
}

} // namespace

void DataOrientedNetworking::_bind_methods() {
    BIND_CONSTANT(MODE_MANUAL);
    BIND_CONSTANT(MODE_SCENE_MULTIPLAYER);
    BIND_CONSTANT(MODE_PACKET_PEER);
    BIND_CONSTANT(MODE_STREAM_PEER);
    BIND_CONSTANT(MODE_DETERMINISTIC_ROLLBACK);

    godot::ClassDB::bind_method(godot::D_METHOD("set_memory_manager_resource", "memory"), &DataOrientedNetworking::set_memory_manager_resource);
    godot::ClassDB::bind_method(godot::D_METHOD("get_memory_manager_resource"), &DataOrientedNetworking::get_memory_manager_resource);
    godot::ClassDB::bind_method(godot::D_METHOD("set_task_graph_resource", "graph"), &DataOrientedNetworking::set_task_graph_resource);
    godot::ClassDB::bind_method(godot::D_METHOD("get_task_graph_resource"), &DataOrientedNetworking::get_task_graph_resource);
    godot::ClassDB::bind_method(godot::D_METHOD("set_wire_schema", "schema"), &DataOrientedNetworking::set_wire_schema);
    godot::ClassDB::bind_method(godot::D_METHOD("get_wire_schema"), &DataOrientedNetworking::get_wire_schema);
    godot::ClassDB::bind_method(godot::D_METHOD("set_rollback_buffer", "buffer"), &DataOrientedNetworking::set_rollback_buffer);
    godot::ClassDB::bind_method(godot::D_METHOD("get_rollback_buffer"), &DataOrientedNetworking::get_rollback_buffer);
    godot::ClassDB::bind_method(godot::D_METHOD("set_max_entities", "max_entities"), &DataOrientedNetworking::set_max_entities);
    godot::ClassDB::bind_method(godot::D_METHOD("get_max_entities"), &DataOrientedNetworking::get_max_entities);
    godot::ClassDB::bind_method(godot::D_METHOD("set_max_packet_bytes", "max_bytes"), &DataOrientedNetworking::set_max_packet_bytes);
    godot::ClassDB::bind_method(godot::D_METHOD("get_max_packet_bytes"), &DataOrientedNetworking::get_max_packet_bytes);
    godot::ClassDB::bind_method(godot::D_METHOD("set_enable_crc32", "enabled"), &DataOrientedNetworking::set_enable_crc32);
    godot::ClassDB::bind_method(godot::D_METHOD("get_enable_crc32"), &DataOrientedNetworking::get_enable_crc32);

    godot::ClassDB::bind_method(godot::D_METHOD("set_topology_mode", "mode"), &DataOrientedNetworking::set_topology_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("get_topology_mode"), &DataOrientedNetworking::get_topology_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("set_auto_attach_scene_multiplayer", "enabled"), &DataOrientedNetworking::set_auto_attach_scene_multiplayer);
    godot::ClassDB::bind_method(godot::D_METHOD("get_auto_attach_scene_multiplayer"), &DataOrientedNetworking::get_auto_attach_scene_multiplayer);
    godot::ClassDB::bind_method(godot::D_METHOD("set_auto_poll_physics", "enabled"), &DataOrientedNetworking::set_auto_poll_physics);
    godot::ClassDB::bind_method(godot::D_METHOD("get_auto_poll_physics"), &DataOrientedNetworking::get_auto_poll_physics);
    godot::ClassDB::bind_method(godot::D_METHOD("set_transfer_channel", "channel"), &DataOrientedNetworking::set_transfer_channel);
    godot::ClassDB::bind_method(godot::D_METHOD("get_transfer_channel"), &DataOrientedNetworking::get_transfer_channel);
    godot::ClassDB::bind_method(godot::D_METHOD("set_default_transfer_mode", "mode"), &DataOrientedNetworking::set_default_transfer_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("get_default_transfer_mode"), &DataOrientedNetworking::get_default_transfer_mode);

    godot::ClassDB::bind_method(godot::D_METHOD("set_deterministic_mode", "enabled"), &DataOrientedNetworking::set_deterministic_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("get_deterministic_mode"), &DataOrientedNetworking::get_deterministic_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("set_require_strict_ieee_build", "required"), &DataOrientedNetworking::set_require_strict_ieee_build);
    godot::ClassDB::bind_method(godot::D_METHOD("get_require_strict_ieee_build"), &DataOrientedNetworking::get_require_strict_ieee_build);
    godot::ClassDB::bind_method(godot::D_METHOD("set_tick_rate_hz", "hz"), &DataOrientedNetworking::set_tick_rate_hz);
    godot::ClassDB::bind_method(godot::D_METHOD("get_tick_rate_hz"), &DataOrientedNetworking::get_tick_rate_hz);
    godot::ClassDB::bind_method(godot::D_METHOD("set_input_delay_ticks", "ticks"), &DataOrientedNetworking::set_input_delay_ticks);
    godot::ClassDB::bind_method(godot::D_METHOD("get_input_delay_ticks"), &DataOrientedNetworking::get_input_delay_ticks);
    godot::ClassDB::bind_method(godot::D_METHOD("set_max_rollback_ticks", "ticks"), &DataOrientedNetworking::set_max_rollback_ticks);
    godot::ClassDB::bind_method(godot::D_METHOD("get_max_rollback_ticks"), &DataOrientedNetworking::get_max_rollback_ticks);
    godot::ClassDB::bind_method(godot::D_METHOD("set_checksum_interval_ticks", "ticks"), &DataOrientedNetworking::set_checksum_interval_ticks);
    godot::ClassDB::bind_method(godot::D_METHOD("get_checksum_interval_ticks"), &DataOrientedNetworking::get_checksum_interval_ticks);
    godot::ClassDB::bind_method(godot::D_METHOD("set_session_seed", "seed"), &DataOrientedNetworking::set_session_seed);
    godot::ClassDB::bind_method(godot::D_METHOD("get_session_seed"), &DataOrientedNetworking::get_session_seed);

    godot::ClassDB::bind_method(godot::D_METHOD("initialize_networking"), &DataOrientedNetworking::initialize_networking);
    godot::ClassDB::bind_method(godot::D_METHOD("attach_multiplayer", "api"), &DataOrientedNetworking::attach_multiplayer);
    godot::ClassDB::bind_method(godot::D_METHOD("detach_multiplayer"), &DataOrientedNetworking::detach_multiplayer);
    godot::ClassDB::bind_method(godot::D_METHOD("set_packet_peer", "peer"), &DataOrientedNetworking::set_packet_peer);
    godot::ClassDB::bind_method(godot::D_METHOD("get_packet_peer"), &DataOrientedNetworking::get_packet_peer);
    godot::ClassDB::bind_method(godot::D_METHOD("set_stream_peer", "stream"), &DataOrientedNetworking::set_stream_peer);
    godot::ClassDB::bind_method(godot::D_METHOD("get_stream_peer"), &DataOrientedNetworking::get_stream_peer);
    godot::ClassDB::bind_method(godot::D_METHOD("get_transport_bridge"), &DataOrientedNetworking::get_transport_bridge);
    godot::ClassDB::bind_method(godot::D_METHOD("poll_incoming", "max_packets"), &DataOrientedNetworking::poll_incoming, DEFVAL(64));

    godot::ClassDB::bind_method(godot::D_METHOD("allocate_network_id", "owner_peer_id"), &DataOrientedNetworking::allocate_network_id, DEFVAL(0));
    godot::ClassDB::bind_method(
        godot::D_METHOD("register_entity", "network_id", "local_index", "authority_peer_id", "interest_mask"),
        &DataOrientedNetworking::register_entity,
        DEFVAL(1),
        DEFVAL(-1)
    );
    godot::ClassDB::bind_method(godot::D_METHOD("unregister_entity_by_net_id", "network_id"), &DataOrientedNetworking::unregister_entity_by_net_id);
    godot::ClassDB::bind_method(godot::D_METHOD("unregister_entity_by_local_index", "local_index"), &DataOrientedNetworking::unregister_entity_by_local_index);
    godot::ClassDB::bind_method(godot::D_METHOD("rebind_local_index", "network_id", "new_local_index"), &DataOrientedNetworking::rebind_local_index);
    godot::ClassDB::bind_method(godot::D_METHOD("get_local_index", "network_id"), &DataOrientedNetworking::get_local_index);
    godot::ClassDB::bind_method(godot::D_METHOD("get_network_id", "local_index"), &DataOrientedNetworking::get_network_id);
    godot::ClassDB::bind_method(godot::D_METHOD("set_entity_authority", "network_id", "peer_id"), &DataOrientedNetworking::set_entity_authority);
    godot::ClassDB::bind_method(godot::D_METHOD("get_entity_authority", "network_id"), &DataOrientedNetworking::get_entity_authority);
    godot::ClassDB::bind_method(godot::D_METHOD("set_entity_interest_mask", "network_id", "mask"), &DataOrientedNetworking::set_entity_interest_mask);
    godot::ClassDB::bind_method(godot::D_METHOD("get_active_entity_count"), &DataOrientedNetworking::get_active_entity_count);

    godot::ClassDB::bind_method(
        godot::D_METHOD("bind_node_entity", "network_id", "node", "local_index"),
        &DataOrientedNetworking::bind_node_entity,
        DEFVAL(-1)
    );
    godot::ClassDB::bind_method(godot::D_METHOD("unbind_node_entity", "network_id"), &DataOrientedNetworking::unbind_node_entity);
    godot::ClassDB::bind_method(
        godot::D_METHOD("import_schema_from_synchronizer", "synchronizer", "default_quantization"),
        &DataOrientedNetworking::import_schema_from_synchronizer,
        DEFVAL(NetworkWireFieldResource::QUANT_U16)
    );
    godot::ClassDB::bind_method(godot::D_METHOD("sync_bound_nodes_to_dod"), &DataOrientedNetworking::sync_bound_nodes_to_dod);
    godot::ClassDB::bind_method(
        godot::D_METHOD("sync_dod_to_bound_nodes", "interpolation_alpha"),
        &DataOrientedNetworking::sync_dod_to_bound_nodes,
        DEFVAL(1.0f)
    );

    godot::ClassDB::bind_method(godot::D_METHOD("write_entity_field", "local_index", "field_index", "value"), &DataOrientedNetworking::write_entity_field);
    godot::ClassDB::bind_method(godot::D_METHOD("read_entity_field", "local_index", "field_index"), &DataOrientedNetworking::read_entity_field);
    godot::ClassDB::bind_method(godot::D_METHOD("mark_entity_dirty", "local_index", "field_mask"), &DataOrientedNetworking::mark_entity_dirty, DEFVAL(-1));
    godot::ClassDB::bind_method(godot::D_METHOD("compute_dirty_from_baseline"), &DataOrientedNetworking::compute_dirty_from_baseline);
    godot::ClassDB::bind_method(godot::D_METHOD("commit_baseline"), &DataOrientedNetworking::commit_baseline);

    godot::ClassDB::bind_method(
        godot::D_METHOD("encode_full_snapshot_packet", "tick", "target_peer_id", "max_bytes"),
        &DataOrientedNetworking::encode_full_snapshot_packet,
        DEFVAL(0),
        DEFVAL(0)
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("encode_delta_packet", "tick", "target_peer_id", "max_bytes"),
        &DataOrientedNetworking::encode_delta_packet,
        DEFVAL(0),
        DEFVAL(0)
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("send_delta_snapshot", "tick", "target_peer_id", "force_full"),
        &DataOrientedNetworking::send_delta_snapshot,
        DEFVAL(0),
        DEFVAL(false)
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("apply_packet", "packet", "sender_peer_id"),
        &DataOrientedNetworking::apply_packet,
        DEFVAL(0)
    );
    godot::ClassDB::bind_method(godot::D_METHOD("acknowledge_peer_tick", "peer_id", "acked_tick"), &DataOrientedNetworking::acknowledge_peer_tick);

    godot::ClassDB::bind_method(godot::D_METHOD("capture_rollback_tick", "tick"), &DataOrientedNetworking::capture_rollback_tick);
    godot::ClassDB::bind_method(godot::D_METHOD("rollback_to_tick", "tick", "reason"), &DataOrientedNetworking::rollback_to_tick, DEFVAL(godot::String()));
    godot::ClassDB::bind_method(
        godot::D_METHOD("submit_input_frame", "tick", "peer_id", "input_mask", "axis", "aim", "extra"),
        &DataOrientedNetworking::submit_input_frame,
        DEFVAL(godot::PackedByteArray())
    );
    godot::ClassDB::bind_method(godot::D_METHOD("get_input_frame", "tick", "peer_id"), &DataOrientedNetworking::get_input_frame);
    godot::ClassDB::bind_method(godot::D_METHOD("encode_input_frame_packet", "tick", "peer_id"), &DataOrientedNetworking::encode_input_frame_packet);
    godot::ClassDB::bind_method(godot::D_METHOD("encode_checksum_packet", "tick"), &DataOrientedNetworking::encode_checksum_packet);
    godot::ClassDB::bind_method(godot::D_METHOD("compute_state_checksum", "tick"), &DataOrientedNetworking::compute_state_checksum);
    godot::ClassDB::bind_method(
        godot::D_METHOD("verify_remote_checksum", "tick", "remote_checksum", "peer_id"),
        &DataOrientedNetworking::verify_remote_checksum,
        DEFVAL(0)
    );
    godot::ClassDB::bind_method(godot::D_METHOD("is_strict_ieee_build"), &DataOrientedNetworking::is_strict_ieee_build);
    godot::ClassDB::bind_method(godot::D_METHOD("get_determinism_report"), &DataOrientedNetworking::get_determinism_report);
    godot::ClassDB::bind_method(godot::D_METHOD("get_network_telemetry"), &DataOrientedNetworking::get_network_telemetry);
    godot::ClassDB::bind_method(godot::D_METHOD("get_buffer_manifest"), &DataOrientedNetworking::get_buffer_manifest);
    godot::ClassDB::bind_method(godot::D_METHOD("describe_active_configuration"), &DataOrientedNetworking::describe_active_configuration);

    godot::ClassDB::bind_method(godot::D_METHOD("_on_multiplayer_peer_packet", "peer_id", "packet"), &DataOrientedNetworking::_on_multiplayer_peer_packet);
    godot::ClassDB::bind_method(godot::D_METHOD("_on_multiplayer_peer_connected", "peer_id"), &DataOrientedNetworking::_on_multiplayer_peer_connected);
    godot::ClassDB::bind_method(godot::D_METHOD("_on_multiplayer_peer_disconnected", "peer_id"), &DataOrientedNetworking::_on_multiplayer_peer_disconnected);

    ADD_GROUP("DOD Arena", "");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::OBJECT, "memory_manager_resource", godot::PROPERTY_HINT_RESOURCE_TYPE, "MemoryManagerResource"), "set_memory_manager_resource", "get_memory_manager_resource");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::OBJECT, "task_graph_resource", godot::PROPERTY_HINT_RESOURCE_TYPE, "TaskGraphResource"), "set_task_graph_resource", "get_task_graph_resource");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::OBJECT, "wire_schema", godot::PROPERTY_HINT_RESOURCE_TYPE, "NetworkWireSchemaResource"), "set_wire_schema", "get_wire_schema");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::OBJECT, "rollback_buffer", godot::PROPERTY_HINT_RESOURCE_TYPE, "NetworkRollbackBufferResource"), "set_rollback_buffer", "get_rollback_buffer");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "max_entities", godot::PROPERTY_HINT_RANGE, "16,262144,16"), "set_max_entities", "get_max_entities");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "max_packet_bytes", godot::PROPERTY_HINT_RANGE, "128,65536,64"), "set_max_packet_bytes", "get_max_packet_bytes");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "enable_crc32"), "set_enable_crc32", "get_enable_crc32");

    ADD_GROUP("Transport & Topology", "");
    ADD_PROPERTY(godot::PropertyInfo(
        godot::Variant::INT, "topology_mode", godot::PROPERTY_HINT_ENUM,
        "Manual,SceneMultiplayer,PacketPeer,StreamPeer,DeterministicRollback"
    ), "set_topology_mode", "get_topology_mode");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "auto_attach_scene_multiplayer"), "set_auto_attach_scene_multiplayer", "get_auto_attach_scene_multiplayer");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "auto_poll_physics"), "set_auto_poll_physics", "get_auto_poll_physics");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "transfer_channel"), "set_transfer_channel", "get_transfer_channel");
    ADD_PROPERTY(godot::PropertyInfo(
        godot::Variant::INT, "default_transfer_mode", godot::PROPERTY_HINT_ENUM,
        "Unreliable,UnreliableOrdered,Reliable"
    ), "set_default_transfer_mode", "get_default_transfer_mode");

    ADD_GROUP("Determinism & Rollback", "");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "deterministic_mode"), "set_deterministic_mode", "get_deterministic_mode");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "require_strict_ieee_build"), "set_require_strict_ieee_build", "get_require_strict_ieee_build");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "tick_rate_hz", godot::PROPERTY_HINT_RANGE, "10,240,1"), "set_tick_rate_hz", "get_tick_rate_hz");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "input_delay_ticks", godot::PROPERTY_HINT_RANGE, "0,16,1"), "set_input_delay_ticks", "get_input_delay_ticks");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "max_rollback_ticks", godot::PROPERTY_HINT_RANGE, "4,512,1"), "set_max_rollback_ticks", "get_max_rollback_ticks");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "checksum_interval_ticks", godot::PROPERTY_HINT_RANGE, "1,240,1"), "set_checksum_interval_ticks", "get_checksum_interval_ticks");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "session_seed"), "set_session_seed", "get_session_seed");

    ADD_SIGNAL(godot::MethodInfo("entity_mapped", godot::PropertyInfo(godot::Variant::INT, "network_id"), godot::PropertyInfo(godot::Variant::INT, "local_index")));
    ADD_SIGNAL(godot::MethodInfo("entity_unmapped", godot::PropertyInfo(godot::Variant::INT, "network_id"), godot::PropertyInfo(godot::Variant::INT, "local_index")));
    ADD_SIGNAL(godot::MethodInfo("packet_ready", godot::PropertyInfo(godot::Variant::INT, "peer_id"), godot::PropertyInfo(godot::Variant::INT, "channel"), godot::PropertyInfo(godot::Variant::INT, "transfer_mode"), godot::PropertyInfo(godot::Variant::PACKED_BYTE_ARRAY, "payload")));
    ADD_SIGNAL(godot::MethodInfo("snapshot_applied", godot::PropertyInfo(godot::Variant::INT, "tick"), godot::PropertyInfo(godot::Variant::INT, "entity_count"), godot::PropertyInfo(godot::Variant::INT, "sender_peer_id")));
    ADD_SIGNAL(godot::MethodInfo("rollback_triggered", godot::PropertyInfo(godot::Variant::INT, "from_tick"), godot::PropertyInfo(godot::Variant::INT, "to_tick"), godot::PropertyInfo(godot::Variant::STRING, "reason")));
    ADD_SIGNAL(godot::MethodInfo("desync_detected", godot::PropertyInfo(godot::Variant::INT, "tick"), godot::PropertyInfo(godot::Variant::INT, "local_checksum"), godot::PropertyInfo(godot::Variant::INT, "remote_checksum"), godot::PropertyInfo(godot::Variant::INT, "peer_id")));
    ADD_SIGNAL(godot::MethodInfo("schema_mismatch", godot::PropertyInfo(godot::Variant::INT, "peer_id"), godot::PropertyInfo(godot::Variant::INT, "expected_hash"), godot::PropertyInfo(godot::Variant::INT, "received_hash")));
}

void DataOrientedNetworking::_ready() {
    if (godot::Engine::get_singleton() && godot::Engine::get_singleton()->is_editor_hint()) {
        return;
    }
    initialize_networking();
    if (auto_attach_scene_multiplayer_ &&
        (topology_mode_ == MODE_SCENE_MULTIPLAYER || topology_mode_ == MODE_DETERMINISTIC_ROLLBACK)) {
        attach_multiplayer(get_multiplayer());
    }
    set_physics_process(auto_poll_physics_);
}

void DataOrientedNetworking::_exit_tree() {
    detach_multiplayer();
}

void DataOrientedNetworking::_physics_process(double p_delta) {
    (void)p_delta;
    if (godot::Engine::get_singleton() && godot::Engine::get_singleton()->is_editor_hint()) {
        return;
    }
    if (auto_poll_physics_) {
        poll_incoming(64);
    }
}

void DataOrientedNetworking::_ensure_transport_bridge() {
    if (transport_bridge_.is_null()) {
        transport_bridge_.instantiate();
    }
}

void DataOrientedNetworking::_sync_schema_to_dod() {
    if (!net_dod_ || wire_schema_.is_null()) {
        return;
    }
    wire_schema_->compile();
    net_dod_->set_compiled_schema(wire_schema_->get_compiled());
}

void DataOrientedNetworking::_sync_det_config_to_dod() {
    if (!net_dod_) {
        return;
    }
    core::DeterministicChannelConfigPOD cfg{};
    cfg.session_seed              = static_cast<uint64_t>(session_seed_);
    cfg.tick_rate_hz              = static_cast<uint32_t>(std::max(10, tick_rate_hz_));
    cfg.input_delay_ticks         = static_cast<uint32_t>(std::max(0, input_delay_ticks_));
    cfg.max_rollback_ticks        = static_cast<uint32_t>(std::max(1, max_rollback_ticks_));
    cfg.checksum_interval_ticks   = static_cast<uint32_t>(std::max(1, checksum_interval_ticks_));
    cfg.require_strict_ieee_build = require_strict_ieee_build_ ? 1u : 0u;
    cfg.canonicalize_floats       = (deterministic_mode_ || require_strict_ieee_build_) ? 1u : 0u;
    cfg.use_fixed_point_wire      = deterministic_mode_ ? 1u : 0u;
    cfg.flush_subnormals          = 1u;
    net_dod_->set_deterministic_config(cfg);
}

uint64_t DataOrientedNetworking::_make_input_key(int64_t p_tick, int32_t p_peer_id) const noexcept {
    const uint64_t t = static_cast<uint64_t>(p_tick);
    const uint64_t p = static_cast<uint32_t>(p_peer_id);
    return (t << 24) ^ (p * 1099511628211ULL);
}

void DataOrientedNetworking::set_memory_manager_resource(const godot::Ref<MemoryManagerResource> &p_mem) {
    memory_manager_resource_ = p_mem;
    if (net_dod_ && p_mem.is_valid() && p_mem->get_backend() != net_dod_->get_memory_manager()) {
        net_dod_.reset();
    }
}

void DataOrientedNetworking::set_task_graph_resource(const godot::Ref<TaskGraphResource> &p_graph) {
    task_graph_resource_ = p_graph;
}

void DataOrientedNetworking::set_wire_schema(const godot::Ref<NetworkWireSchemaResource> &p_schema) {
    wire_schema_ = p_schema;
    _sync_schema_to_dod();
}

void DataOrientedNetworking::set_rollback_buffer(const godot::Ref<NetworkRollbackBufferResource> &p_rb) {
    rollback_buffer_ = p_rb;
}

void DataOrientedNetworking::set_max_entities(int p_max) {
    max_entities_ = std::clamp(p_max, 16, 262144);
}

void DataOrientedNetworking::set_max_packet_bytes(int p_bytes) {
    max_packet_bytes_ = std::clamp(p_bytes, 128, 65536);
}

void DataOrientedNetworking::set_topology_mode(int p_mode) {
    topology_mode_ = std::clamp(p_mode, 0, 4);
}

void DataOrientedNetworking::set_auto_poll_physics(bool p_enabled) {
    auto_poll_physics_ = p_enabled;
    if (is_inside_tree()) {
        set_physics_process(auto_poll_physics_);
    }
}

void DataOrientedNetworking::set_default_transfer_mode(int p_mode) {
    default_transfer_mode_ = std::clamp(p_mode, 0, 2);
}

void DataOrientedNetworking::set_deterministic_mode(bool p_enabled) {
    deterministic_mode_ = p_enabled;
    _sync_det_config_to_dod();
}

void DataOrientedNetworking::set_require_strict_ieee_build(bool p_req) {
    require_strict_ieee_build_ = p_req;
    _sync_det_config_to_dod();
}

void DataOrientedNetworking::set_tick_rate_hz(int p_hz) {
    tick_rate_hz_ = std::clamp(p_hz, 10, 240);
    _sync_det_config_to_dod();
}

void DataOrientedNetworking::set_input_delay_ticks(int p_ticks) {
    input_delay_ticks_ = std::clamp(p_ticks, 0, 16);
    _sync_det_config_to_dod();
}

void DataOrientedNetworking::set_max_rollback_ticks(int p_ticks) {
    max_rollback_ticks_ = std::clamp(p_ticks, 4, 512);
    _sync_det_config_to_dod();
}

void DataOrientedNetworking::set_checksum_interval_ticks(int p_ticks) {
    checksum_interval_ticks_ = std::clamp(p_ticks, 1, 240);
    _sync_det_config_to_dod();
}

void DataOrientedNetworking::set_session_seed(int64_t p_seed) {
    session_seed_ = p_seed;
    _sync_det_config_to_dod();
}

bool DataOrientedNetworking::initialize_networking() {
    if (require_strict_ieee_build_ && !core::networking::is_strict_ieee_build()) {
        godot::UtilityFunctions::push_error(
            "DataOrientedNetworking: require_strict_ieee_build is enabled, but library was compiled without strict_ieee=yes!"
        );
        return false;
    }

    _ensure_transport_bridge();
    if (wire_schema_.is_null()) {
        wire_schema_ = NetworkWireSchemaResource::create_transform_3d_schema();
    }
    wire_schema_->compile();

    core::NetworkBufferCapacities caps{};
    caps.max_entities            = static_cast<uint32_t>(std::max(16, max_entities_));
    caps.max_entity_record_bytes = std::max<uint32_t>(64u, wire_schema_->get_compiled().raw_entity_bytes);
    caps.rollback_history_ticks  = static_cast<uint32_t>(std::max(4, max_rollback_ticks_));
    caps.rollback_bytes_per_tick = std::max<uint32_t>(4096u, caps.max_entities * caps.max_entity_record_bytes);
    caps.packet_scratch_bytes    = static_cast<uint32_t>(std::max(4096, max_packet_bytes_ * 4));

    std::shared_ptr<core::MemoryManagerDOD> shared_mgr;
    if (memory_manager_resource_.is_valid()) {
        shared_mgr = memory_manager_resource_->get_backend();
        if (!shared_mgr) {
            memory_manager_resource_->initialize_backend();
            shared_mgr = memory_manager_resource_->get_backend();
        }
    }
    if (!net_dod_) {
        net_dod_ = std::make_unique<core::NetworkDOD>(shared_mgr, caps);
    } else {
        net_dod_->initialize_buffers(caps);
    }

    _sync_schema_to_dod();
    _sync_det_config_to_dod();
    return net_dod_->get_buffer_manifest().is_initialized();
}

bool DataOrientedNetworking::attach_multiplayer(const godot::Ref<godot::MultiplayerAPI> &p_api) {
    detach_multiplayer();
    if (p_api.is_null()) {
        return false;
    }
    multiplayer_api_ = p_api;

    const godot::Callable pkt_cb = godot::Callable(this, "_on_multiplayer_peer_packet");
    const godot::Callable con_cb = godot::Callable(this, "_on_multiplayer_peer_connected");
    const godot::Callable dis_cb = godot::Callable(this, "_on_multiplayer_peer_disconnected");

    if (godot::SceneMultiplayer *sm = godot::Object::cast_to<godot::SceneMultiplayer>(p_api.ptr())) {
        if (!sm->is_connected("peer_packet", pkt_cb)) {
            sm->connect("peer_packet", pkt_cb);
        }
    }
    if (!p_api->is_connected("peer_connected", con_cb)) {
        p_api->connect("peer_connected", con_cb);
    }
    if (!p_api->is_connected("peer_disconnected", dis_cb)) {
        p_api->connect("peer_disconnected", dis_cb);
    }
    multiplayer_signals_connected_ = true;
    return true;
}

void DataOrientedNetworking::detach_multiplayer() {
    if (multiplayer_signals_connected_ && multiplayer_api_.is_valid()) {
        const godot::Callable pkt_cb = godot::Callable(this, "_on_multiplayer_peer_packet");
        const godot::Callable con_cb = godot::Callable(this, "_on_multiplayer_peer_connected");
        const godot::Callable dis_cb = godot::Callable(this, "_on_multiplayer_peer_disconnected");

        if (godot::SceneMultiplayer *sm = godot::Object::cast_to<godot::SceneMultiplayer>(multiplayer_api_.ptr())) {
            if (sm->is_connected("peer_packet", pkt_cb)) {
                sm->disconnect("peer_packet", pkt_cb);
            }
        }
        if (multiplayer_api_->is_connected("peer_connected", con_cb)) {
            multiplayer_api_->disconnect("peer_connected", con_cb);
        }
        if (multiplayer_api_->is_connected("peer_disconnected", dis_cb)) {
            multiplayer_api_->disconnect("peer_disconnected", dis_cb);
        }
    }
    multiplayer_signals_connected_ = false;
    multiplayer_api_.unref();
}

void DataOrientedNetworking::set_packet_peer(const godot::Ref<godot::PacketPeer> &p_peer) { packet_peer_ = p_peer; }
void DataOrientedNetworking::set_stream_peer(const godot::Ref<godot::StreamPeer> &p_stream) { stream_peer_ = p_stream; }

godot::Ref<NetworkTransportBridge> DataOrientedNetworking::get_transport_bridge() {
    _ensure_transport_bridge();
    return transport_bridge_;
}

void DataOrientedNetworking::_on_multiplayer_peer_packet(int64_t p_peer_id, const godot::PackedByteArray &p_packet) {
    apply_packet(p_packet, static_cast<int32_t>(p_peer_id));
}

void DataOrientedNetworking::_on_multiplayer_peer_connected(int64_t p_peer_id) {
    if (net_dod_) {
        (void)net_dod_->get_or_create_peer(static_cast<int32_t>(p_peer_id));
    }
}

void DataOrientedNetworking::_on_multiplayer_peer_disconnected(int64_t p_peer_id) {
    if (net_dod_) {
        net_dod_->remove_peer(static_cast<int32_t>(p_peer_id));
    }
}

int DataOrientedNetworking::poll_incoming(int32_t p_max_packets) {
    _ensure_transport_bridge();
    int applied = 0;
    if (packet_peer_.is_valid()) {
        const godot::TypedArray<godot::PackedByteArray> pkts = transport_bridge_->poll_packet_peer(packet_peer_, p_max_packets);
        for (int i = 0; i < pkts.size(); ++i) {
            const godot::Dictionary res = apply_packet(pkts[i], 0);
            if (static_cast<bool>(res.get("ok", false))) {
                ++applied;
            }
        }
    }
    if (stream_peer_.is_valid()) {
        const godot::TypedArray<godot::PackedByteArray> pkts = transport_bridge_->poll_framed_stream(stream_peer_, p_max_packets);
        for (int i = 0; i < pkts.size(); ++i) {
            const godot::Dictionary res = apply_packet(pkts[i], 0);
            if (static_cast<bool>(res.get("ok", false))) {
                ++applied;
            }
        }
    }
    return applied;
}

int64_t DataOrientedNetworking::allocate_network_id(int32_t p_owner_peer_id) {
    if (!net_dod_) {
        initialize_networking();
    }
    const uint32_t owner = (p_owner_peer_id > 0)
        ? static_cast<uint32_t>(p_owner_peer_id)
        : static_cast<uint32_t>(resolve_local_peer_id(multiplayer_api_));
    return static_cast<int64_t>(net_dod_->allocate_network_id(owner));
}

bool DataOrientedNetworking::register_entity(
    int64_t p_net_id,
    int32_t p_local_index,
    int32_t p_authority_peer_id,
    int64_t p_interest_mask
) {
    if (!net_dod_) {
        initialize_networking();
    }
    if (p_local_index < 0 || p_net_id == 0) {
        return false;
    }
    const bool ok = net_dod_->register_entity(
        static_cast<uint64_t>(p_net_id),
        static_cast<uint32_t>(p_local_index),
        p_authority_peer_id,
        static_cast<uint64_t>(p_interest_mask),
        static_cast<uint64_t>(std::max<int64_t>(0, current_tick_))
    );
    if (ok) {
        emit_signal("entity_mapped", p_net_id, p_local_index);
    }
    return ok;
}

bool DataOrientedNetworking::unregister_entity_by_net_id(int64_t p_net_id) {
    if (!net_dod_) return false;
    const int32_t prev_idx = get_local_index(p_net_id);
    const bool ok = net_dod_->unregister_entity_by_net_id(static_cast<uint64_t>(p_net_id));
    if (ok) {
        bound_nodes_.erase(static_cast<uint64_t>(p_net_id));
        emit_signal("entity_unmapped", p_net_id, prev_idx);
    }
    return ok;
}

bool DataOrientedNetworking::unregister_entity_by_local_index(int32_t p_local_index) {
    if (!net_dod_ || p_local_index < 0) return false;
    const int64_t nid = get_network_id(p_local_index);
    const bool ok = net_dod_->unbind_local_index(static_cast<uint32_t>(p_local_index));
    if (ok) {
        if (nid != 0) {
            bound_nodes_.erase(static_cast<uint64_t>(nid));
        }
        emit_signal("entity_unmapped", nid, p_local_index);
    }
    return ok;
}

bool DataOrientedNetworking::rebind_local_index(int64_t p_net_id, int32_t p_new_local_index) {
    if (!net_dod_ || p_new_local_index < 0) return false;
    return net_dod_->rebind_local_index(static_cast<uint64_t>(p_net_id), static_cast<uint32_t>(p_new_local_index));
}

int32_t DataOrientedNetworking::get_local_index(int64_t p_net_id) const {
    if (!net_dod_) return -1;
    const uint32_t idx = net_dod_->get_entity_map().find_local_index(static_cast<uint64_t>(p_net_id));
    return (idx == core::INVALID_ID) ? -1 : static_cast<int32_t>(idx);
}

int64_t DataOrientedNetworking::get_network_id(int32_t p_local_index) const {
    if (!net_dod_ || p_local_index < 0) return 0;
    return static_cast<int64_t>(net_dod_->get_entity_map().find_network_id(static_cast<uint32_t>(p_local_index)));
}

void DataOrientedNetworking::set_entity_authority(int64_t p_net_id, int32_t p_peer_id) {
    if (!net_dod_) return;
    if (core::NetworkEntityMetaPOD *meta = net_dod_->get_entity_map().find_meta_by_net_id(static_cast<uint64_t>(p_net_id))) {
        meta->authority_peer_id = p_peer_id;
    }
}

int32_t DataOrientedNetworking::get_entity_authority(int64_t p_net_id) const {
    if (!net_dod_) return 0;
    const core::NetworkEntityMetaPOD *meta = net_dod_->get_entity_map().find_meta_by_net_id(static_cast<uint64_t>(p_net_id));
    return meta ? meta->authority_peer_id : 0;
}

void DataOrientedNetworking::set_entity_interest_mask(int64_t p_net_id, int64_t p_mask) {
    if (!net_dod_) return;
    if (core::NetworkEntityMetaPOD *meta = net_dod_->get_entity_map().find_meta_by_net_id(static_cast<uint64_t>(p_net_id))) {
        meta->interest_group_mask = static_cast<uint64_t>(p_mask);
    }
}

int32_t DataOrientedNetworking::get_active_entity_count() const {
    return net_dod_ ? static_cast<int32_t>(net_dod_->get_entity_map().active_count()) : 0;
}

int32_t DataOrientedNetworking::bind_node_entity(int64_t p_net_id, godot::Node *p_node, int32_t p_local_index) {
    if (!net_dod_) {
        initialize_networking();
    }
    if (!p_node) return -1;

    const int64_t nid = (p_net_id != 0) ? p_net_id : allocate_network_id(p_node->get_multiplayer_authority());
    int32_t slot = p_local_index;
    if (slot < 0) {
        slot = get_local_index(nid);
        if (slot < 0) {
            // Find next free local index sequentially
            for (uint32_t i = 0u; i < net_dod_->get_capacities().max_entities; ++i) {
                if (net_dod_->get_entity_map().find_network_id(i) == core::INVALID_NETWORK_ENTITY_ID) {
                    slot = static_cast<int32_t>(i);
                    break;
                }
            }
        }
    }
    if (slot < 0 || !register_entity(nid, slot, p_node->get_multiplayer_authority(), -1)) {
        return -1;
    }
    bound_nodes_[static_cast<uint64_t>(nid)] = godot::ObjectID(p_node->get_instance_id());
    return slot;
}

void DataOrientedNetworking::unbind_node_entity(int64_t p_net_id) {
    bound_nodes_.erase(static_cast<uint64_t>(p_net_id));
}

godot::Ref<NetworkWireSchemaResource> DataOrientedNetworking::import_schema_from_synchronizer(
    godot::MultiplayerSynchronizer *p_sync,
    int p_default_quantization
) {
    if (!p_sync) {
        return godot::Ref<NetworkWireSchemaResource>();
    }
    auto schema = NetworkWireSchemaResource::from_scene_replication_config(
        p_sync->get_replication_config(),
        p_default_quantization
    );
    if (schema.is_valid()) {
        set_wire_schema(schema);
    }
    return schema;
}

int DataOrientedNetworking::sync_bound_nodes_to_dod() {
    if (!net_dod_ || wire_schema_.is_null()) return 0;
    const int field_count = wire_schema_->get_field_count();
    int synced = 0;
    for (const auto &[nid, oid] : bound_nodes_) {
        godot::Node *node = godot::Object::cast_to<godot::Node>(godot::ObjectDB::get_instance(oid));
        if (!node) continue;
        const int32_t slot = get_local_index(static_cast<int64_t>(nid));
        if (slot < 0) continue;

        for (int fi = 0; fi < field_count; ++fi) {
            godot::Ref<NetworkWireFieldResource> f = wire_schema_->get_field(fi);
            if (f.is_null()) continue;
            const godot::NodePath np = f->get_node_property_path();
            const godot::Variant val = np.is_empty()
                ? node->get(godot::StringName(f->get_field_name()))
                : node->get_indexed(np);
            if (val.get_type() != godot::Variant::NIL) {
                write_entity_field(slot, fi, val);
            }
        }
        ++synced;
    }
    return synced;
}

int DataOrientedNetworking::sync_dod_to_bound_nodes(float p_interpolation_alpha) {
    if (!net_dod_ || wire_schema_.is_null()) return 0;
    const auto &compiled = net_dod_->get_compiled_schema();
    if (!compiled.is_valid()) return 0;

    const float alpha = std::clamp(p_interpolation_alpha, 0.0f, 1.0f);
    const uint8_t *cur  = net_dod_->get_state_current_ptr();
    const uint8_t *prev = net_dod_->get_state_prev_interp_ptr();
    if (!cur) return 0;

    const int field_count = wire_schema_->get_field_count();
    int synced = 0;
    for (const auto &[nid, oid] : bound_nodes_) {
        godot::Node *node = godot::Object::cast_to<godot::Node>(godot::ObjectDB::get_instance(oid));
        if (!node) continue;
        const int32_t slot = get_local_index(static_cast<int64_t>(nid));
        if (slot < 0) continue;

        const size_t base_off = static_cast<size_t>(slot) * compiled.raw_entity_bytes;
        for (int fi = 0; fi < field_count && fi < static_cast<int>(compiled.fields.size()); ++fi) {
            godot::Ref<NetworkWireFieldResource> f = wire_schema_->get_field(fi);
            if (f.is_null()) continue;
            const core::WireFieldDescPOD &fd = compiled.fields[static_cast<size_t>(fi)];
            godot::Variant val = read_variant_from_field(fd, cur + base_off + fd.record_byte_offset);
            if (alpha < 1.0f && prev && (fd.flags & core::WIRE_FIELD_INTERPOLATE) != 0u) {
                const godot::Variant pval = read_variant_from_field(fd, prev + base_off + fd.record_byte_offset);
                if (val.get_type() == godot::Variant::VECTOR3 && pval.get_type() == godot::Variant::VECTOR3) {
                    val = static_cast<godot::Vector3>(pval).lerp(static_cast<godot::Vector3>(val), alpha);
                } else if (val.get_type() == godot::Variant::QUATERNION && pval.get_type() == godot::Variant::QUATERNION) {
                    val = static_cast<godot::Quaternion>(pval).slerp(static_cast<godot::Quaternion>(val), alpha);
                } else if (val.get_type() == godot::Variant::VECTOR2 && pval.get_type() == godot::Variant::VECTOR2) {
                    val = static_cast<godot::Vector2>(pval).lerp(static_cast<godot::Vector2>(val), alpha);
                }
            }
            const godot::NodePath np = f->get_node_property_path();
            if (np.is_empty()) {
                node->set(godot::StringName(f->get_field_name()), val);
            } else {
                node->set_indexed(np, val);
            }
        }
        ++synced;
    }
    return synced;
}

bool DataOrientedNetworking::write_entity_field(int32_t p_local_index, int32_t p_field_index, const godot::Variant &p_value) {
    if (!net_dod_) return false;
    const auto &schema = net_dod_->get_compiled_schema();
    if (!schema.is_valid() || p_local_index < 0 ||
        static_cast<uint32_t>(p_local_index) >= net_dod_->get_capacities().max_entities ||
        p_field_index < 0 || static_cast<size_t>(p_field_index) >= schema.fields.size()) {
        return false;
    }
    uint8_t *cur = net_dod_->get_state_current_ptr();
    if (!cur) return false;
    const core::WireFieldDescPOD &f = schema.fields[static_cast<size_t>(p_field_index)];
    uint8_t *dst = cur + static_cast<size_t>(p_local_index) * schema.raw_entity_bytes + f.record_byte_offset;
    return write_variant_to_field(f, dst, p_value);
}

godot::Variant DataOrientedNetworking::read_entity_field(int32_t p_local_index, int32_t p_field_index) const {
    if (!net_dod_) return godot::Variant();
    const auto &schema = net_dod_->get_compiled_schema();
    if (!schema.is_valid() || p_local_index < 0 ||
        static_cast<uint32_t>(p_local_index) >= net_dod_->get_capacities().max_entities ||
        p_field_index < 0 || static_cast<size_t>(p_field_index) >= schema.fields.size()) {
        return godot::Variant();
    }
    const uint8_t *cur = net_dod_->get_state_current_ptr();
    if (!cur) return godot::Variant();
    const core::WireFieldDescPOD &f = schema.fields[static_cast<size_t>(p_field_index)];
    return read_variant_from_field(f, cur + static_cast<size_t>(p_local_index) * schema.raw_entity_bytes + f.record_byte_offset);
}

void DataOrientedNetworking::mark_entity_dirty(int32_t p_local_index, int64_t p_field_mask) {
    if (net_dod_ && p_local_index >= 0) {
        net_dod_->mark_entity_dirty(static_cast<uint32_t>(p_local_index), static_cast<uint64_t>(p_field_mask));
    }
}

int DataOrientedNetworking::compute_dirty_from_baseline() {
    return net_dod_ ? static_cast<int>(net_dod_->compute_dirty_from_baseline()) : 0;
}

void DataOrientedNetworking::commit_baseline() {
    if (net_dod_) {
        net_dod_->commit_baseline();
    }
}

godot::PackedByteArray DataOrientedNetworking::encode_full_snapshot_packet(int64_t p_tick, int32_t p_target_peer_id, int32_t p_max_bytes) {
    godot::PackedByteArray pkt;
    if (!net_dod_) initialize_networking();
    const uint32_t cap = static_cast<uint32_t>(p_max_bytes > 0 ? p_max_bytes : max_packet_bytes_);
    pkt.resize(static_cast<int64_t>(cap));
    const auto res = net_dod_->encode_snapshot(
        static_cast<uint64_t>(std::max<int64_t>(0, p_tick)),
        p_target_peer_id,
        resolve_local_peer_id(multiplayer_api_),
        true,
        enable_crc32_,
        cap,
        std::span<uint8_t>(pkt.ptrw(), static_cast<size_t>(pkt.size()))
    );
    if (!res.ok) {
        pkt.clear();
        return pkt;
    }
    pkt.resize(static_cast<int64_t>(res.bytes_written));
    current_tick_ = std::max(current_tick_, p_tick);
    return pkt;
}

godot::PackedByteArray DataOrientedNetworking::encode_delta_packet(int64_t p_tick, int32_t p_target_peer_id, int32_t p_max_bytes) {
    godot::PackedByteArray pkt;
    if (!net_dod_) initialize_networking();
    const uint32_t cap = static_cast<uint32_t>(p_max_bytes > 0 ? p_max_bytes : max_packet_bytes_);
    pkt.resize(static_cast<int64_t>(cap));
    const auto res = net_dod_->encode_snapshot(
        static_cast<uint64_t>(std::max<int64_t>(0, p_tick)),
        p_target_peer_id,
        resolve_local_peer_id(multiplayer_api_),
        false,
        enable_crc32_,
        cap,
        std::span<uint8_t>(pkt.ptrw(), static_cast<size_t>(pkt.size()))
    );
    if (!res.ok) {
        pkt.clear();
        return pkt;
    }
    pkt.resize(static_cast<int64_t>(res.bytes_written));
    current_tick_ = std::max(current_tick_, p_tick);
    return pkt;
}

bool DataOrientedNetworking::send_delta_snapshot(int64_t p_tick, int32_t p_target_peer_id, bool p_force_full) {
    if (!net_dod_) initialize_networking();
    _ensure_transport_bridge();
    if (!p_force_full) {
        (void)compute_dirty_from_baseline();
    }
    const godot::PackedByteArray pkt = p_force_full
        ? encode_full_snapshot_packet(p_tick, p_target_peer_id, max_packet_bytes_)
        : encode_delta_packet(p_tick, p_target_peer_id, max_packet_bytes_);
    if (pkt.is_empty()) {
        return false;
    }

    emit_signal("packet_ready", p_target_peer_id, transfer_channel_, default_transfer_mode_, pkt);

    bool sent = false;
    if (topology_mode_ == MODE_SCENE_MULTIPLAYER || topology_mode_ == MODE_DETERMINISTIC_ROLLBACK) {
        if (multiplayer_api_.is_valid() && multiplayer_api_->has_multiplayer_peer()) {
            sent = transport_bridge_->send_via_multiplayer(
                multiplayer_api_, p_target_peer_id, pkt, default_transfer_mode_, transfer_channel_
            );
        }
    } else if (topology_mode_ == MODE_PACKET_PEER && packet_peer_.is_valid()) {
        sent = transport_bridge_->send_via_packet_peer(packet_peer_, pkt);
    } else if (topology_mode_ == MODE_STREAM_PEER && stream_peer_.is_valid()) {
        sent = transport_bridge_->send_framed_stream(stream_peer_, pkt);
    } else {
        sent = true; // MODE_MANUAL relies on packet_ready / returned bytes
    }

    if (sent && !p_force_full) {
        commit_baseline();
    }
    return sent;
}

godot::Dictionary DataOrientedNetworking::apply_packet(const godot::PackedByteArray &p_packet, int32_t p_sender_peer_id) {
    godot::Dictionary out;
    if (!net_dod_) initialize_networking();
    _ensure_transport_bridge();

    const godot::PackedByteArray reassembled = transport_bridge_->feed_mtu_chunk(p_packet);
    const godot::PackedByteArray &active_pkt = reassembled.is_empty() ? p_packet : reassembled;

    core::NetworkPacketHeaderPOD hdr{};
    bool crc_ok = false;
    const std::span<const uint8_t> bytes(active_pkt.ptr(), static_cast<size_t>(active_pkt.size()));
    if (!core::networking::validate_packet_integrity(bytes, hdr, crc_ok)) {
        out["ok"]           = false;
        out["crc_mismatch"] = !crc_ok;
        return out;
    }

    const int32_t sender = (p_sender_peer_id != 0) ? p_sender_peer_id : hdr.sender_peer_id;
    const auto ptype = static_cast<core::NetworkPacketType>(hdr.packet_type);

    if (ptype == core::NetworkPacketType::STATE_CHECKSUM) {
        uint64_t r_fnv = 0ULL;
        uint32_t r_crc = 0u;
        const bool ok = core::networking::decode_checksum_packet(bytes, hdr, r_fnv, r_crc);
        out["ok"]          = ok;
        out["packet_type"] = static_cast<int>(ptype);
        out["tick"]        = static_cast<int64_t>(hdr.tick);
        if (ok) {
            out["checksum_matched"] = verify_remote_checksum(static_cast<int64_t>(hdr.tick), static_cast<int64_t>(r_fnv), sender);
        }
        return out;
    }

    if (ptype == core::NetworkPacketType::INPUT_FRAME) {
        core::NetworkInputFramePOD inp{};
        const bool ok = core::networking::decode_input_frame_packet(bytes, hdr, inp);
        out["ok"]          = ok;
        out["packet_type"] = static_cast<int>(ptype);
        if (ok) {
            input_history_[_make_input_key(static_cast<int64_t>(inp.tick), inp.peer_id)] = inp;
            (void)net_dod_->push_input_frame(inp);
            out["tick"]    = static_cast<int64_t>(inp.tick);
            out["peer_id"] = inp.peer_id;
        }
        return out;
    }

    if (ptype == core::NetworkPacketType::ACK_FRAME) {
        net_dod_->acknowledge_peer_tick(sender, hdr.tick, hdr.ack_sequence);
        out["ok"]          = true;
        out["packet_type"] = static_cast<int>(ptype);
        out["tick"]        = static_cast<int64_t>(hdr.tick);
        return out;
    }

    const auto res = net_dod_->apply_snapshot_packet(bytes);
    if (res.schema_mismatch) {
        emit_signal(
            "schema_mismatch",
            sender,
            static_cast<int64_t>(net_dod_->get_compiled_schema().schema_hash),
            static_cast<int64_t>(res.header.schema_hash)
        );
    } else if (res.ok) {
        emit_signal("snapshot_applied", static_cast<int64_t>(res.header.tick), static_cast<int>(res.entities_applied), sender);
    }

    godot::PackedInt32Array unknown_arr;
    out["ok"]               = res.ok;
    out["packet_type"]      = static_cast<int>(res.header.packet_type);
    out["tick"]             = static_cast<int64_t>(res.header.tick);
    out["entities_applied"] = static_cast<int>(res.entities_applied);
    out["schema_mismatch"]  = res.schema_mismatch;
    out["crc_mismatch"]     = res.crc_mismatch;
    out["unknown_count"]    = static_cast<int>(res.unknown_network_ids.size());
    return out;
}

void DataOrientedNetworking::acknowledge_peer_tick(int32_t p_peer_id, int64_t p_acked_tick) {
    if (net_dod_ && p_acked_tick >= 0) {
        net_dod_->acknowledge_peer_tick(p_peer_id, static_cast<uint64_t>(p_acked_tick));
    }
}

bool DataOrientedNetworking::capture_rollback_tick(int64_t p_tick) {
    if (!net_dod_ || p_tick < 0) return false;
    current_tick_ = std::max(current_tick_, p_tick);
    const bool dod_ok = net_dod_->capture_rollback_frame(static_cast<uint64_t>(p_tick), 0ULL);
    if (rollback_buffer_.is_valid() && net_dod_->get_state_current_ptr()) {
        const size_t bytes = std::min<size_t>(
            static_cast<size_t>(net_dod_->get_capacities().max_entities) * net_dod_->get_compiled_schema().raw_entity_bytes,
            static_cast<size_t>(rollback_buffer_->get_bytes_per_frame())
        );
        godot::PackedByteArray arr;
        arr.resize(static_cast<int64_t>(bytes));
        std::memcpy(arr.ptrw(), net_dod_->get_state_current_ptr(), bytes);
        (void)rollback_buffer_->capture_tick_bytes(p_tick, arr);
    }
    return dod_ok;
}

bool DataOrientedNetworking::rollback_to_tick(int64_t p_tick, const godot::String &p_reason) {
    if (!net_dod_ || p_tick < 0) return false;
    const int64_t from_tick = current_tick_;
    if (!net_dod_->restore_rollback_frame(static_cast<uint64_t>(p_tick))) {
        return false;
    }
    const uint32_t depth = static_cast<uint32_t>(std::max<int64_t>(0, from_tick - p_tick));
    auto &tel = net_dod_->get_telemetry_mut();
    tel.max_rollback_depth = std::max(tel.max_rollback_depth, depth);
    current_tick_ = p_tick;
    emit_signal("rollback_triggered", from_tick, p_tick, p_reason);
    return true;
}

bool DataOrientedNetworking::submit_input_frame(
    int64_t p_tick,
    int32_t p_peer_id,
    int64_t p_input_mask,
    const godot::Vector3 &p_axis,
    const godot::Vector2 &p_aim,
    const godot::PackedByteArray &p_extra
) {
    if (!net_dod_) initialize_networking();
    core::NetworkInputFramePOD inp{};
    inp.tick       = static_cast<uint64_t>(std::max<int64_t>(0, p_tick));
    inp.input_mask = static_cast<uint64_t>(p_input_mask);
    inp.peer_id    = p_peer_id;
    inp.axis_x_q16 = core::networking::fixed_q16_from_float(static_cast<float>(p_axis.x));
    inp.axis_y_q16 = core::networking::fixed_q16_from_float(static_cast<float>(p_axis.y));
    inp.axis_z_q16 = core::networking::fixed_q16_from_float(static_cast<float>(p_axis.z));
    inp.aim_x_q16  = core::networking::fixed_q16_from_float(static_cast<float>(p_aim.x));
    inp.aim_y_q16  = core::networking::fixed_q16_from_float(static_cast<float>(p_aim.y));
    const uint8_t plen = static_cast<uint8_t>(std::min<int64_t>(20, p_extra.size()));
    inp.payload_len = plen;
    if (plen > 0u) {
        std::memcpy(inp.payload_bytes, p_extra.ptr(), plen);
    }
    input_history_[_make_input_key(p_tick, p_peer_id)] = inp;
    return net_dod_->push_input_frame(inp);
}

godot::Dictionary DataOrientedNetworking::get_input_frame(int64_t p_tick, int32_t p_peer_id) const {
    godot::Dictionary d;
    auto it = input_history_.find(_make_input_key(p_tick, p_peer_id));
    if (it == input_history_.end()) {
        d["found"] = false;
        return d;
    }
    const core::NetworkInputFramePOD &inp = it->second;
    d["found"]      = true;
    d["tick"]       = static_cast<int64_t>(inp.tick);
    d["peer_id"]    = inp.peer_id;
    d["input_mask"] = static_cast<int64_t>(inp.input_mask);
    d["axis"] = godot::Vector3(
        core::networking::fixed_q16_to_float(inp.axis_x_q16),
        core::networking::fixed_q16_to_float(inp.axis_y_q16),
        core::networking::fixed_q16_to_float(inp.axis_z_q16)
    );
    d["aim"] = godot::Vector2(
        core::networking::fixed_q16_to_float(inp.aim_x_q16),
        core::networking::fixed_q16_to_float(inp.aim_y_q16)
    );
    return d;
}

godot::PackedByteArray DataOrientedNetworking::encode_input_frame_packet(int64_t p_tick, int32_t p_peer_id) {
    godot::PackedByteArray pkt;
    if (!net_dod_) initialize_networking();
    auto it = input_history_.find(_make_input_key(p_tick, p_peer_id));
    if (it == input_history_.end()) return pkt;

    pkt.resize(256);
    const size_t sz = core::networking::encode_input_frame_packet(
        it->second,
        net_dod_->get_compiled_schema().schema_hash,
        resolve_local_peer_id(multiplayer_api_),
        net_dod_->next_tx_sequence(),
        enable_crc32_,
        std::span<uint8_t>(pkt.ptrw(), static_cast<size_t>(pkt.size()))
    );
    if (sz == 0u) {
        pkt.clear();
    } else {
        pkt.resize(static_cast<int64_t>(sz));
    }
    return pkt;
}

godot::PackedByteArray DataOrientedNetworking::encode_checksum_packet(int64_t p_tick) {
    godot::PackedByteArray pkt;
    if (!net_dod_) initialize_networking();
    const int64_t fnv = compute_state_checksum(p_tick);
    uint32_t crc = 0u;
    if (const core::NetworkRollbackFrameHeaderPOD *hdr = net_dod_->get_rollback_ring().find_header(static_cast<uint64_t>(std::max<int64_t>(0, p_tick)))) {
        crc = hdr->state_crc32;
    }
    pkt.resize(128);
    const size_t sz = core::networking::encode_checksum_packet(
        static_cast<uint64_t>(std::max<int64_t>(0, p_tick)),
        net_dod_->get_compiled_schema().schema_hash,
        resolve_local_peer_id(multiplayer_api_),
        net_dod_->next_tx_sequence(),
        static_cast<uint64_t>(fnv),
        crc,
        enable_crc32_,
        std::span<uint8_t>(pkt.ptrw(), static_cast<size_t>(pkt.size()))
    );
    if (sz == 0u) {
        pkt.clear();
    } else {
        pkt.resize(static_cast<int64_t>(sz));
    }
    return pkt;
}

int64_t DataOrientedNetworking::compute_state_checksum(int64_t p_tick) {
    if (!net_dod_) initialize_networking();
    if (p_tick >= 0) {
        if (const core::NetworkRollbackFrameHeaderPOD *hdr = net_dod_->get_rollback_ring().find_header(static_cast<uint64_t>(p_tick))) {
            return static_cast<int64_t>(hdr->state_fnv1a_64);
        }
    }
    const uint8_t *cur = net_dod_->get_state_current_ptr();
    const auto &schema = net_dod_->get_compiled_schema();
    if (!cur || !schema.is_valid()) return 0;

    const size_t bytes = static_cast<size_t>(net_dod_->get_capacities().max_entities) * schema.raw_entity_bytes;
    uint64_t fnv = 0ULL;
    uint32_t crc = 0u;
    core::networking::compute_canonical_state_digest(
        &schema,
        std::span<const uint8_t>(cur, bytes),
        net_dod_->get_capacities().max_entities,
        deterministic_mode_ || require_strict_ieee_build_,
        true,
        fnv,
        crc
    );
    return static_cast<int64_t>(fnv);
}

bool DataOrientedNetworking::verify_remote_checksum(int64_t p_tick, int64_t p_remote_checksum, int32_t p_peer_id) {
    if (!net_dod_ || p_tick < 0) return false;
    const auto cmp = net_dod_->get_rollback_ring().compare_remote_checksum(
        static_cast<uint64_t>(p_tick),
        static_cast<uint64_t>(p_remote_checksum)
    );
    const int64_t local_cs = cmp.tick_found ? static_cast<int64_t>(cmp.local_fnv1a64) : compute_state_checksum(p_tick);
    const bool matched = (local_cs == p_remote_checksum);
    auto &tel = net_dod_->get_telemetry_mut();
    if (matched) {
        ++tel.checksum_matches;
    } else {
        ++tel.checksum_mismatches;
        emit_signal("desync_detected", p_tick, local_cs, p_remote_checksum, p_peer_id);
    }
    return matched;
}

bool DataOrientedNetworking::is_strict_ieee_build() const {
    return core::networking::is_strict_ieee_build();
}

godot::Dictionary DataOrientedNetworking::get_determinism_report() const {
    const core::DeterministicEnvironmentReportPOD r = core::networking::verify_deterministic_environment();
    godot::Dictionary d;
    d["strict_ieee_build"]     = (r.strict_ieee_macro != 0u);
    d["is_iec559_float"]       = (r.is_iec559_float != 0u);
    d["is_iec559_double"]      = (r.is_iec559_double != 0u);
    d["is_little_endian"]      = (r.is_little_endian != 0u);
    d["rounding_mode_nearest"] = (r.rounding_mode_nearest != 0u);
    d["simd_mode_code"]        = static_cast<int>(r.simd_mode_code);
    d["pointer_size_bytes"]    = static_cast<int>(r.pointer_size_bytes);
    d["deterministic_ready"]   = (r.deterministic_ready != 0u);
    d["schema_deterministic"]  = wire_schema_.is_valid() ? wire_schema_->is_deterministic_safe() : false;
    return d;
}

godot::Dictionary DataOrientedNetworking::get_network_telemetry() const {
    godot::Dictionary d;
    if (!net_dod_) return d;
    const core::NetworkTelemetryPOD &t = net_dod_->get_telemetry();
    d["packets_encoded"]          = static_cast<int64_t>(t.packets_encoded);
    d["packets_decoded"]          = static_cast<int64_t>(t.packets_decoded);
    d["bytes_encoded"]            = static_cast<int64_t>(t.bytes_encoded);
    d["bytes_decoded"]            = static_cast<int64_t>(t.bytes_decoded);
    d["raw_state_bytes"]          = static_cast<int64_t>(t.raw_state_bytes);
    d["compression_ratio"]        = (t.bytes_encoded > 0ULL) ? (static_cast<double>(t.raw_state_bytes) / static_cast<double>(t.bytes_encoded)) : 1.0;
    d["dirty_entities_last_tick"] = static_cast<int>(t.dirty_entities_last_tick);
    d["total_entities_last_tick"] = static_cast<int>(t.total_entities_last_tick);
    d["rollbacks_triggered"]      = static_cast<int>(t.rollbacks_triggered);
    d["max_rollback_depth"]       = static_cast<int>(t.max_rollback_depth);
    d["checksum_matches"]         = static_cast<int>(t.checksum_matches);
    d["checksum_mismatches"]      = static_cast<int>(t.checksum_mismatches);
    d["schema_mismatches"]        = static_cast<int>(t.schema_mismatches);
    d["active_entities"]          = get_active_entity_count();
    d["rollback_frames"]          = static_cast<int>(net_dod_->get_rollback_ring().frame_count());
    return d;
}

godot::Dictionary DataOrientedNetworking::get_buffer_manifest() const {
    godot::Dictionary d;
    if (!net_dod_) return d;
    const core::NetworkBufferManifest &m = net_dod_->get_buffer_manifest();
    d["entity_meta_buffer_id"]         = static_cast<int64_t>(m.entity_meta_buffer_id);
    d["state_current_buffer_id"]       = static_cast<int64_t>(m.state_current_buffer_id);
    d["state_baseline_buffer_id"]      = static_cast<int64_t>(m.state_baseline_buffer_id);
    d["state_prev_interp_buffer_id"]   = static_cast<int64_t>(m.state_prev_interp_buffer_id);
    d["dirty_entity_bitset_buffer_id"] = static_cast<int64_t>(m.dirty_entity_bitset_buffer_id);
    d["dirty_field_mask_buffer_id"]    = static_cast<int64_t>(m.dirty_field_mask_buffer_id);
    d["rollback_ring_buffer_id"]       = static_cast<int64_t>(m.rollback_ring_buffer_id);
    d["input_ring_buffer_id"]          = static_cast<int64_t>(m.input_ring_buffer_id);
    d["packet_tx_scratch_buffer_id"]   = static_cast<int64_t>(m.packet_tx_scratch_buffer_id);
    d["packet_rx_scratch_buffer_id"]   = static_cast<int64_t>(m.packet_rx_scratch_buffer_id);
    return d;
}

godot::String DataOrientedNetworking::describe_active_configuration() const {
    const char *mode_name = "Manual";
    switch (topology_mode_) {
        case MODE_SCENE_MULTIPLAYER:      mode_name = "SceneMultiplayer"; break;
        case MODE_PACKET_PEER:            mode_name = "PacketPeer"; break;
        case MODE_STREAM_PEER:            mode_name = "StreamPeer"; break;
        case MODE_DETERMINISTIC_ROLLBACK: mode_name = "DeterministicRollback"; break;
        default: break;
    }
    return godot::vformat(
        "DataOrientedNetworking | Topology: %s | StrictIEEE: %s | Entities: %d/%d | Rollback: %d ticks | Schema: %s",
        mode_name,
        is_strict_ieee_build() ? "Yes" : "No",
        get_active_entity_count(),
        max_entities_,
        max_rollback_ticks_,
        wire_schema_.is_valid() ? wire_schema_->get_schema_name() : godot::String("<none>")
    );
}

} // namespace ideam::godot_ext
