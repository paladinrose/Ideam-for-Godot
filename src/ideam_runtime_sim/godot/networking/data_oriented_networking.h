#pragma once

/**
 * @file data_oriented_networking.h
 * @brief SceneTree DOD networking coordinator unifying `NetworkDOD`, `NetworkWireSchemaResource`,
 *        `NetworkRollbackBufferResource`, `NetworkTransportBridge`, `SceneMultiplayer`,
 *        `MultiplayerSynchronizer`, `PacketPeer`, `StreamPeer`, and `strict_ieee` deterministic channels.
 */

#include "export.h"
#include "core/networking/networking_common.h"
#include "core/networking/networking_determinism.h"
#include "godot/memory/memory_manager_resource.h"
#include "godot/networking/network_dod.h"
#include "godot/networking/network_rollback_buffer_resource.h"
#include "godot/networking/network_transport_bridge.h"
#include "godot/networking/network_wire_schema_resource.h"
#include "godot/tasks/task_graph_resource.h"

#include <godot_cpp/classes/multiplayer_api.hpp>
#include <godot_cpp/classes/multiplayer_synchronizer.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/packet_peer.hpp>
#include <godot_cpp/classes/stream_peer.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <memory>
#include <unordered_map>

namespace ideam::godot_ext {

/**
 * @brief SceneTree `Node` exposing DOD wire schemas, dirty-bitset delta compression,
 *        `NetworkEntityID <-> LocalDODIndex` remapping, rollback, and all Godot networking transports.
 */
class IDEAM_RUNTIME_SIM_API DataOrientedNetworking : public godot::Node {
    GDCLASS(DataOrientedNetworking, godot::Node)

public:
    enum TopologyModeConst : int64_t {
        MODE_MANUAL                 = static_cast<int64_t>(core::NetworkTopologyMode::MODE_MANUAL),
        MODE_SCENE_MULTIPLAYER      = static_cast<int64_t>(core::NetworkTopologyMode::MODE_SCENE_MULTIPLAYER),
        MODE_PACKET_PEER            = static_cast<int64_t>(core::NetworkTopologyMode::MODE_PACKET_PEER),
        MODE_STREAM_PEER            = static_cast<int64_t>(core::NetworkTopologyMode::MODE_STREAM_PEER),
        MODE_DETERMINISTIC_ROLLBACK = static_cast<int64_t>(core::NetworkTopologyMode::MODE_DETERMINISTIC_ROLLBACK)
    };

private:
    std::unique_ptr<core::NetworkDOD> net_dod_;

    godot::Ref<MemoryManagerResource> memory_manager_resource_;
    godot::Ref<TaskGraphResource> task_graph_resource_;
    godot::Ref<NetworkWireSchemaResource> wire_schema_;
    godot::Ref<NetworkRollbackBufferResource> rollback_buffer_;
    godot::Ref<NetworkTransportBridge> transport_bridge_;

    godot::Ref<godot::MultiplayerAPI> multiplayer_api_;
    godot::Ref<godot::PacketPeer> packet_peer_;
    godot::Ref<godot::StreamPeer> stream_peer_;
    bool multiplayer_signals_connected_ = false;

    int max_entities_     = 4096;
    int max_packet_bytes_ = 1200;
    bool enable_crc32_    = true;

    int topology_mode_                = MODE_SCENE_MULTIPLAYER;
    bool auto_attach_scene_multiplayer_ = true;
    bool auto_poll_physics_           = false;
    int transfer_channel_             = 0;
    int default_transfer_mode_        = NetworkTransportBridge::TRANSFER_UNRELIABLE_ORDERED;

    bool deterministic_mode_        = false;
    bool require_strict_ieee_build_ = false;
    int tick_rate_hz_               = 60;
    int input_delay_ticks_          = 2;
    int max_rollback_ticks_         = 64;
    int checksum_interval_ticks_    = 15;
    int64_t session_seed_           = 0x494445414D4E4554LL;

    int64_t current_tick_ = 0;

    std::unordered_map<uint64_t, godot::ObjectID> bound_nodes_;
    std::unordered_map<uint64_t, core::NetworkInputFramePOD> input_history_;

    void _sync_schema_to_dod();
    void _sync_det_config_to_dod();
    void _on_multiplayer_peer_packet(int64_t p_peer_id, const godot::PackedByteArray &p_packet);
    void _on_multiplayer_peer_connected(int64_t p_peer_id);
    void _on_multiplayer_peer_disconnected(int64_t p_peer_id);
    void _ensure_transport_bridge();
    [[nodiscard]] uint64_t _make_input_key(int64_t p_tick, int32_t p_peer_id) const noexcept;

protected:
    static void _bind_methods();

public:
    DataOrientedNetworking() = default;
    ~DataOrientedNetworking() override = default;

    void _ready() override;
    void _exit_tree() override;
    void _physics_process(double p_delta) override;

    // --- Inspector Properties ---
    void set_memory_manager_resource(const godot::Ref<MemoryManagerResource> &p_mem);
    [[nodiscard]] godot::Ref<MemoryManagerResource> get_memory_manager_resource() const { return memory_manager_resource_; }

    void set_task_graph_resource(const godot::Ref<TaskGraphResource> &p_graph);
    [[nodiscard]] godot::Ref<TaskGraphResource> get_task_graph_resource() const { return task_graph_resource_; }

    void set_wire_schema(const godot::Ref<NetworkWireSchemaResource> &p_schema);
    [[nodiscard]] godot::Ref<NetworkWireSchemaResource> get_wire_schema() const { return wire_schema_; }

    void set_rollback_buffer(const godot::Ref<NetworkRollbackBufferResource> &p_rb);
    [[nodiscard]] godot::Ref<NetworkRollbackBufferResource> get_rollback_buffer() const { return rollback_buffer_; }

    void set_max_entities(int p_max);
    [[nodiscard]] int get_max_entities() const { return max_entities_; }

    void set_max_packet_bytes(int p_bytes);
    [[nodiscard]] int get_max_packet_bytes() const { return max_packet_bytes_; }

    void set_enable_crc32(bool p_enabled) { enable_crc32_ = p_enabled; }
    [[nodiscard]] bool get_enable_crc32() const { return enable_crc32_; }

    void set_topology_mode(int p_mode);
    [[nodiscard]] int get_topology_mode() const { return topology_mode_; }

    void set_auto_attach_scene_multiplayer(bool p_enabled) { auto_attach_scene_multiplayer_ = p_enabled; }
    [[nodiscard]] bool get_auto_attach_scene_multiplayer() const { return auto_attach_scene_multiplayer_; }

    void set_auto_poll_physics(bool p_enabled);
    [[nodiscard]] bool get_auto_poll_physics() const { return auto_poll_physics_; }

    void set_transfer_channel(int p_channel) { transfer_channel_ = p_channel; }
    [[nodiscard]] int get_transfer_channel() const { return transfer_channel_; }

    void set_default_transfer_mode(int p_mode);
    [[nodiscard]] int get_default_transfer_mode() const { return default_transfer_mode_; }

    void set_deterministic_mode(bool p_enabled);
    [[nodiscard]] bool get_deterministic_mode() const { return deterministic_mode_; }

    void set_require_strict_ieee_build(bool p_req);
    [[nodiscard]] bool get_require_strict_ieee_build() const { return require_strict_ieee_build_; }

    void set_tick_rate_hz(int p_hz);
    [[nodiscard]] int get_tick_rate_hz() const { return tick_rate_hz_; }

    void set_input_delay_ticks(int p_ticks);
    [[nodiscard]] int get_input_delay_ticks() const { return input_delay_ticks_; }

    void set_max_rollback_ticks(int p_ticks);
    [[nodiscard]] int get_max_rollback_ticks() const { return max_rollback_ticks_; }

    void set_checksum_interval_ticks(int p_ticks);
    [[nodiscard]] int get_checksum_interval_ticks() const { return checksum_interval_ticks_; }

    void set_session_seed(int64_t p_seed);
    [[nodiscard]] int64_t get_session_seed() const { return session_seed_; }

    // --- Lifecycle & Transports ---
    bool initialize_networking();
    bool attach_multiplayer(const godot::Ref<godot::MultiplayerAPI> &p_api);
    void detach_multiplayer();
    void set_packet_peer(const godot::Ref<godot::PacketPeer> &p_peer);
    [[nodiscard]] godot::Ref<godot::PacketPeer> get_packet_peer() const { return packet_peer_; }
    void set_stream_peer(const godot::Ref<godot::StreamPeer> &p_stream);
    [[nodiscard]] godot::Ref<godot::StreamPeer> get_stream_peer() const { return stream_peer_; }
    [[nodiscard]] godot::Ref<NetworkTransportBridge> get_transport_bridge();
    int poll_incoming(int32_t p_max_packets = 64);

    // --- Entity Identity Mapping ---
    [[nodiscard]] int64_t allocate_network_id(int32_t p_owner_peer_id = 0);
    bool register_entity(
        int64_t p_net_id,
        int32_t p_local_index,
        int32_t p_authority_peer_id = 1,
        int64_t p_interest_mask = -1
    );
    bool unregister_entity_by_net_id(int64_t p_net_id);
    bool unregister_entity_by_local_index(int32_t p_local_index);
    bool rebind_local_index(int64_t p_net_id, int32_t p_new_local_index);
    [[nodiscard]] int32_t get_local_index(int64_t p_net_id) const;
    [[nodiscard]] int64_t get_network_id(int32_t p_local_index) const;
    void set_entity_authority(int64_t p_net_id, int32_t p_peer_id);
    [[nodiscard]] int32_t get_entity_authority(int64_t p_net_id) const;
    void set_entity_interest_mask(int64_t p_net_id, int64_t p_mask);
    [[nodiscard]] int32_t get_active_entity_count() const;

    // --- SceneTree & MultiplayerSynchronizer Bridge ---
    int32_t bind_node_entity(int64_t p_net_id, godot::Node *p_node, int32_t p_local_index = -1);
    void unbind_node_entity(int64_t p_net_id);
    godot::Ref<NetworkWireSchemaResource> import_schema_from_synchronizer(
        godot::MultiplayerSynchronizer *p_sync,
        int p_default_quantization = NetworkWireFieldResource::QUANT_U16
    );
    int sync_bound_nodes_to_dod();
    int sync_dod_to_bound_nodes(float p_interpolation_alpha = 1.0f);

    // --- State, Dirty Bitset & Packet Encode/Decode ---
    bool write_entity_field(int32_t p_local_index, int32_t p_field_index, const godot::Variant &p_value);
    [[nodiscard]] godot::Variant read_entity_field(int32_t p_local_index, int32_t p_field_index) const;
    void mark_entity_dirty(int32_t p_local_index, int64_t p_field_mask = -1);
    int compute_dirty_from_baseline();
    void commit_baseline();

    [[nodiscard]] godot::PackedByteArray encode_full_snapshot_packet(
        int64_t p_tick,
        int32_t p_target_peer_id = 0,
        int32_t p_max_bytes = 0
    );
    [[nodiscard]] godot::PackedByteArray encode_delta_packet(
        int64_t p_tick,
        int32_t p_target_peer_id = 0,
        int32_t p_max_bytes = 0
    );
    bool send_delta_snapshot(int64_t p_tick, int32_t p_target_peer_id = 0, bool p_force_full = false);
    godot::Dictionary apply_packet(const godot::PackedByteArray &p_packet, int32_t p_sender_peer_id = 0);
    void acknowledge_peer_tick(int32_t p_peer_id, int64_t p_acked_tick);

    // --- Rollback & Deterministic Channel ---
    bool capture_rollback_tick(int64_t p_tick);
    bool rollback_to_tick(int64_t p_tick, const godot::String &p_reason = "");
    bool submit_input_frame(
        int64_t p_tick,
        int32_t p_peer_id,
        int64_t p_input_mask,
        const godot::Vector3 &p_axis,
        const godot::Vector2 &p_aim,
        const godot::PackedByteArray &p_extra = godot::PackedByteArray()
    );
    [[nodiscard]] godot::Dictionary get_input_frame(int64_t p_tick, int32_t p_peer_id) const;
    [[nodiscard]] godot::PackedByteArray encode_input_frame_packet(int64_t p_tick, int32_t p_peer_id);
    [[nodiscard]] godot::PackedByteArray encode_checksum_packet(int64_t p_tick);
    [[nodiscard]] int64_t compute_state_checksum(int64_t p_tick);
    bool verify_remote_checksum(int64_t p_tick, int64_t p_remote_checksum, int32_t p_peer_id = 0);

    [[nodiscard]] bool is_strict_ieee_build() const;
    [[nodiscard]] godot::Dictionary get_determinism_report() const;

    // --- Observability ---
    [[nodiscard]] godot::Dictionary get_network_telemetry() const;
    [[nodiscard]] godot::Dictionary get_buffer_manifest() const;
    [[nodiscard]] godot::String describe_active_configuration() const;

    [[nodiscard]] core::NetworkDOD *get_network_dod() const noexcept { return net_dod_.get(); }
};

} // namespace ideam::godot_ext
